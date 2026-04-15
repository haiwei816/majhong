// ============================================================================
// IMatchManager.h - SessionServer 匹配管理接口 + 跨服协议结构体
// ============================================================================
//
// 本文件定义征途式分布式架构中的核心通信协议和接口：
//
//   ┌───────────────┐                    ┌───────────────┐
//   │ SessionServer │ ←───── 跨服协议 ──→ │  GameServer   │
//   │ (状态/匹配)    │   ProtoHeader      │ (场景/战斗)   │
//   └───────┬───────┘   固定数组结构体    └───────┬───────┘
//           │                                     │
//           │ IMatchManager                       │ GameServerHandler
//           │ (匹配队列管理)                       │ (客户端请求路由)
//           │                                     │
//    MatchRequest/Result                  ClientProtocol
//    (STL 容器,业务层)                    (LuaTable → C++ 结构体)
//
// 文件内容分为四大模块:
//   1. 匹配系统 (MatchRequest/MatchResult/IMatchManager)
//   2. 跨服协议 (ProtoType/ProtoHeader/SS2GS_*/GS2SS_*)
//   3. 客户端协议 (ClientProtocol 命名空间)
//   4. 请求处理器 (GameServerHandler 类)
//
// 设计原则:
//   - 跨服协议使用固定大小数组 → 确定的内存布局，方便网络序列化
//   - 业务层使用 STL 容器 → 灵活、安全、易维护
//   - 匹配接口为纯虚类 → 支持不同匹配策略的替换
//
// C++98 严格模式, 允许使用 STL 容器
// ============================================================================

#ifndef I_MATCH_MANAGER_H
#define I_MATCH_MANAGER_H

#include "MahjongDefs.h"
#include <string>
#include <vector>

// ============================================================================
// 前向声明
// ============================================================================
struct LuaTable;   // 客户端 Lua 协议容器 (由引擎提供, 此处仅前向声明)
class MahjongRoom; // 麻将房间 (定义在 MahjongRoom.h)

// ############################################################################
//
//  第一部分: 匹配系统
//
//  SessionServer 负责管理玩家的匹配队列。
//  当匹配成功后，通过跨服协议通知 GameServer 创建房间。
//
//  匹配流程:
//    玩家请求匹配 → 加入队列(MatchRequest) → 定时 TryMatch()
//    → 匹配成功(MatchResult) → 发送 SS2GS_CreateRoom → GameServer 创建房间
//
// ############################################################################

// ============================================================================
// MatchRequest - 匹配请求
// ============================================================================
// 玩家发起匹配时提交的信息，用于匹配算法的输入。
// ============================================================================
struct MatchRequest {
    int         userId;         // 玩家唯一ID
    int         rating;         // ELO 评分或段位值，用于实力匹配
    int         gameMode;       // 游戏模式: 0=快速赛, 1=排位赛, 2=好友房
    int         requestTime;    // 请求时间戳(秒)，用于超时检测和优先级
    std::string nickname;       // 玩家昵称，传递给房间用于显示

    MatchRequest()
        : userId(0), rating(0), gameMode(0), requestTime(0)
    {}
};

// ============================================================================
// MatchPlayerInfo - 匹配结果中的单个玩家信息
// ============================================================================
struct MatchPlayerInfo {
    int         userId;         // 玩家唯一ID
    int         rating;         // ELO 评分
    int         seatIdx;        // 分配的座位号 0-3（东南西北）
    std::string nickname;       // 玩家昵称

    MatchPlayerInfo()
        : userId(0), rating(0), seatIdx(0)
    {}
};

// ============================================================================
// MatchResult - 匹配结果
// ============================================================================
// 匹配成功后输出的结果，包含房间ID和所有匹配到的玩家。
// ============================================================================
struct MatchResult {
    int                         roomId;     // 分配的房间ID
    std::vector<MatchPlayerInfo> players;   // 匹配到的玩家列表
    bool                        success;    // 是否匹配成功

    MatchResult()
        : roomId(0), success(false)
    {}
};

// ============================================================================
// IMatchManager - SessionServer 匹配管理接口（纯虚基类）
// ============================================================================
//
// 匹配管理器的抽象接口，支持多种匹配策略的实现：
//   - 简单匹配: 凑齐人数即开
//   - ELO 匹配: 按评分区间匹配
//   - 超时放宽: 等待时间越长，匹配范围越大
//
// 典型使用:
//   IMatchManager* matcher = new SimpleMatchManager();
//   matcher->RequestMatch(req);
//   // 在定时器中:
//   MatchResult result;
//   if (matcher->TryMatch(result)) {
//       // 发送 SS2GS_CreateRoom 到 GameServer
//   }
// ============================================================================
class IMatchManager {
public:
    virtual ~IMatchManager() {}

    /// 玩家请求加入匹配队列
    /// @param req 匹配请求信息
    /// @return 是否成功加入队列（重复请求返回 false）
    virtual bool RequestMatch(const MatchRequest& req) = 0;

    /// 取消匹配
    /// @param userId 要取消的玩家ID
    /// @return 是否成功取消（不在队列中返回 false）
    virtual bool CancelMatch(int userId) = 0;

    /// 尝试执行一次匹配（Tick 驱动, SessionServer 定时调用）
    /// @param result [输出] 匹配结果
    /// @return 是否匹配成功（true = result 有效）
    virtual bool TryMatch(MatchResult& result) = 0;

    /// 获取当前排队人数，用于监控和调试
    virtual int GetQueueSize() const = 0;
};

// ############################################################################
//
//  第二部分: 跨服通信协议
//
//  GameServer ←→ SessionServer 之间的结构化消息。
//
//  设计要点:
//    - 使用 ProtoHeader 统一协议头（类型/房间ID/时间戳/长度）
//    - 内部数组使用固定大小（如 players[PLAYER_COUNT]）
//      原因: 网络序列化需要确定的内存布局，不能用 std::vector
//    - 业务层（MatchRequest 等）使用 STL 容器，仅在序列化时转换
//
//  协议方向:
//    SS2GS_* → SessionServer 发给 GameServer 的消息
//    GS2SS_* → GameServer 发给 SessionServer 的消息
//
// ############################################################################

// ============================================================================
// ProtoType - 协议类型枚举
// ============================================================================
// 编号规则:
//   1000-1999: SessionServer → GameServer
//   2000-2999: GameServer → SessionServer
// ============================================================================
namespace ProtoType {
    enum Enum {
        // --- SessionServer → GameServer ---
        SS2GS_CREATE_ROOM      = 1001,  // 创建房间（匹配成功后）
        SS2GS_PLAYER_JOIN      = 1002,  // 玩家加入（断线重连等）
        SS2GS_PLAYER_LEAVE     = 1003,  // 玩家离开（主动退出）
        SS2GS_FORCE_CLOSE_ROOM = 1004,  // 强制关闭房间（管理员操作）

        // --- GameServer → SessionServer ---
        GS2SS_ROOM_CREATED     = 2001,  // 房间创建完成（确认回执）
        GS2SS_ROUND_RESULT     = 2002,  // 一局结果（结算数据）
        GS2SS_ROOM_CLOSED      = 2003,  // 房间已关闭（所有局结束）
        GS2SS_PLAYER_DISCONNECT= 2004   // 玩家断线通知
    };
}

// ============================================================================
// ProtoHeader - 统一协议头
// ============================================================================
// 所有跨服消息的公共头部，包含路由和元数据信息。
// ============================================================================
struct ProtoHeader {
    int     protoType;      // 协议类型（ProtoType::Enum）
    int     roomId;         // 房间ID（用于消息路由）
    int     timestamp;      // 发送时间戳（秒级）
    int     dataLength;     // 后续数据长度（字节），用于变长消息

    ProtoHeader()
        : protoType(0), roomId(0), timestamp(0), dataLength(0)
    {}
};

// ============================================================================
// SS2GS_CreateRoom - 创建房间消息
// ============================================================================
// SessionServer 匹配成功后，发送此消息给 GameServer 创建房间。
//
// 数据流:
//   SessionServer.TryMatch() 成功
//     → 填充 SS2GS_CreateRoom（玩家信息、游戏模式）
//     → 序列化后通过网络发送
//     → GameServer.OnCreateRoom() 接收并创建 MahjongRoom
//
// 注意: players[] 使用固定大小数组（MahjongConfig::PLAYER_COUNT = 4）
//       因为网络协议需要确定的内存布局。
// ============================================================================
struct SS2GS_CreateRoom {
    ProtoHeader header;         // 协议头
    int     gameMode;           // 游戏模式 (0=快速, 1=排位, 2=好友房)
    int     playerCount;        // 实际玩家数量 (≤ PLAYER_COUNT)

    /// 单个玩家的入场信息
    struct PlayerEntry {
        int userId;             // 玩家唯一ID
        int rating;             // ELO 评分
        int seatIdx;            // 座位号 0-3（东南西北）

        PlayerEntry() : userId(0), rating(0), seatIdx(0) {}
    };

    // 固定大小数组: 网络协议要求确定的内存布局
    PlayerEntry players[MahjongConfig::PLAYER_COUNT];

    SS2GS_CreateRoom()
        : gameMode(0), playerCount(0)
    {
        header.protoType = ProtoType::SS2GS_CREATE_ROOM;
    }
};

// ============================================================================
// GS2SS_RoundResult - 一局结果消息
// ============================================================================
// GameServer 一局结束后，将结算数据发送给 SessionServer。
// SessionServer 用于更新玩家积分、ELO、段位等持久数据。
//
// 包含内容:
//   - 胜负信息（赢家/流局/自摸）
//   - 所有玩家的积分变动
//   - 本局出现的番型列表（用于统计和成就系统）
// ============================================================================
struct GS2SS_RoundResult {
    ProtoHeader header;         // 协议头
    int     roundIndex;         // 第几局（从 0 开始）
    int     winnerUserId;       // 赢家用户ID（-1 表示流局）
    bool    isZiMo;             // 是否自摸（影响积分计算方式）

    /// 单个玩家的积分变动
    struct ScoreEntry {
        int userId;             // 玩家ID
        int scoreDelta;         // 积分变化量（正=赢, 负=输）
        int cumulativeScore;    // 本房累计积分

        ScoreEntry() : userId(0), scoreDelta(0), cumulativeScore(0) {}
    };
    int scoreCount;             // 有效积分条目数
    ScoreEntry scores[MahjongConfig::PLAYER_COUNT]; // 各玩家积分

    /// 番型记录
    struct FanEntry {
        int fanType;            // 番型枚举值（FanType::Enum）
        int fanValue;           // 实际番数（可能被配置覆盖）

        FanEntry() : fanType(0), fanValue(0) {}
    };
    int fanCount;               // 有效番型条目数
    FanEntry fans[FanType::FAN_TYPE_COUNT]; // 出现的番型列表

    GS2SS_RoundResult()
        : roundIndex(0), winnerUserId(-1), isZiMo(false)
        , scoreCount(0), fanCount(0)
    {
        header.protoType = ProtoType::GS2SS_ROUND_RESULT;
    }
};

// ============================================================================
// GS2SS_RoomClosed - 房间关闭消息
// ============================================================================
// 房间所有局结束（或异常关闭）后，通知 SessionServer 回收资源。
// ============================================================================
struct GS2SS_RoomClosed {
    ProtoHeader header;         // 协议头
    int     totalRounds;        // 总共进行的局数
    int     reason;             // 关闭原因: 0=正常结束, 1=全员断线, 2=超时

    GS2SS_RoomClosed()
        : totalRounds(0), reason(0)
    {
        header.protoType = ProtoType::GS2SS_ROOM_CLOSED;
    }
};

// ############################################################################
//
//  第三部分: 客户端协议
//
//  客户端（Lua 脚本）通过 network 层发送 LuaTable 到服务端。
//  GameServer 将 LuaTable 解析为 ClientRequest 结构体，
//  再调用 MahjongRoom 的对应方法。
//
//  数据流:
//    客户端 Lua → LuaTable → [网络传输] → GameServer
//    → ClientRequest (C++ 结构体) → GameServerHandler.OnClientRequest()
//    → MahjongRoom.OnDiscard() / OnDeclareAction() / ...
//
// ############################################################################

// ============================================================================
// ClientProtocol 命名空间
// ============================================================================
namespace ClientProtocol {

    // ========================================================================
    // RequestType - 客户端请求类型枚举
    // ========================================================================
    // 对应客户端 Lua 侧的协议号定义。
    // ========================================================================
    namespace RequestType {
        enum Enum {
            DISCARD         = 1,    // 出牌（附带 tile 参数）
            DECLARE_ACTION  = 2,    // 声明动作：吃/碰/杠/胡/过
            ZI_MO           = 3,    // 自摸胡牌
            AN_KONG         = 4,    // 暗杠（附带 tile 参数）
            JIA_KONG        = 5,    // 加杠（附带 tile 参数）
            READY           = 6,    // 玩家准备（由 SessionServer 处理）
            CHAT            = 7     // 聊天消息（由独立系统处理）
        };
    }

    // ========================================================================
    // ClientRequest - 客户端请求结构体
    // ========================================================================
    // 从 LuaTable 解析后的统一请求格式。
    // 不同请求类型使用不同的字段子集：
    //
    //   DISCARD:        type + userId + tile
    //   DECLARE_ACTION: type + userId + action + chiChoice(吃时)
    //   ZI_MO:          type + userId
    //   AN_KONG:        type + userId + tile
    //   JIA_KONG:       type + userId + tile
    //   READY:          type + userId
    //   CHAT:           type + userId + chatMessage
    // ========================================================================
    struct ClientRequest {
        RequestType::Enum   type;           // 请求类型
        int                 userId;         // 发起请求的玩家ID
        int                 tile;           // 牌编码 (出牌/暗杠/加杠时使用)
        int                 action;         // Action::Enum (声明动作时使用)
        ChiOption           chiChoice;      // 吃牌组合 (吃牌时使用)
        std::string         chatMessage;    // 聊天消息 (聊天时使用)

        ClientRequest()
            : type(RequestType::DISCARD)
            , userId(0), tile(0), action(0)
        {}
    };
}

// ############################################################################
//
//  第四部分: GameServerHandler - 请求处理器
//
//  GameServer 端的核心请求路由器。
//  负责将客户端请求和跨服消息转发给 MahjongRoom 处理。
//
//  职责:
//    1. 绑定 MahjongRoom 实例
//    2. 通过 userId 查找 playerIdx（座位号映射）
//    3. 将 ClientRequest 路由到 MahjongRoom 的对应方法
//    4. 处理 SessionServer 的创建房间请求
//
//  生命周期:
//    BindRoom() → 多次 OnClientRequest() → 析构（room_ 由外部管理）
//
// ############################################################################

// ============================================================================
// GameServerHandler 类声明
// ============================================================================
class GameServerHandler {
public:
    GameServerHandler();
    ~GameServerHandler();

    /// 绑定房间实例
    /// @param room 由外部创建和管理的 MahjongRoom 指针
    /// @note room 的生命周期由外部负责，Handler 不负责释放
    void BindRoom(MahjongRoom* room);

    /// 处理客户端请求（核心入口）
    /// @param req 已解析的客户端请求
    /// @return 请求是否处理成功
    /// @note 内部通过 switch-case 路由到 MahjongRoom 的具体方法
    bool OnClientRequest(const ClientProtocol::ClientRequest& req);

    /// 处理 SessionServer 创建房间请求
    /// @param msg 创建房间消息（包含玩家列表和游戏模式）
    /// @return 房间是否创建成功
    /// @note 创建完成后自动调用 StartRound() 开始第一局
    bool OnCreateRoom(const SS2GS_CreateRoom& msg);

private:
    MahjongRoom* room_;         // 绑定的房间实例（非拥有，不负责释放）

    /// 通过 userId 查找 playerIdx（座位号）
    /// @return 0-3 的座位号，未找到返回 -1
    int FindPlayerIdx(int userId) const;

    // 禁止拷贝（C++98 惯用法）
    GameServerHandler(const GameServerHandler&);
    GameServerHandler& operator=(const GameServerHandler&);
};

#endif // I_MATCH_MANAGER_H
