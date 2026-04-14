// ============================================================================
// IMatchManager.h - SessionServer 匹配管理接口 + 跨服协议结构体
// ============================================================================
// 征途式分布式架构:
//   SessionServer (状态/匹配) ←→ GameServer (场景/战斗)
//
// SessionServer 通过 IMatchManager 接口管理匹配队列;
// GameServer 通过 OnClientRequest 接收客户端 Lua 协议.
// 跨服通信使用自定义 C++ 结构体 (柔性数组).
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
struct LuaTable;   // 客户端 Lua 协议容器 (由引擎提供)
class MahjongRoom;

// ============================================================================
// 匹配请求
// ============================================================================
struct MatchRequest {
    int         userId;
    int         rating;         // ELO 或段位
    int         gameMode;       // 0=快速赛, 1=排位赛, 2=好友房
    int         requestTime;    // 请求时间戳(秒)
    std::string nickname;       // 玩家昵称

    MatchRequest()
        : userId(0), rating(0), gameMode(0), requestTime(0)
    {}
};

// ============================================================================
// 匹配结果
// ============================================================================
struct MatchPlayerInfo {
    int         userId;
    int         rating;
    int         seatIdx;        // 座位号 0-3
    std::string nickname;

    MatchPlayerInfo()
        : userId(0), rating(0), seatIdx(0)
    {}
};

struct MatchResult {
    int                         roomId;
    std::vector<MatchPlayerInfo> players;
    bool                        success;

    MatchResult()
        : roomId(0), success(false)
    {}
};

// ============================================================================
// IMatchManager - SessionServer 匹配管理接口
// ============================================================================
class IMatchManager {
public:
    virtual ~IMatchManager() {}

    // 玩家请求匹配
    virtual bool RequestMatch(const MatchRequest& req) = 0;

    // 取消匹配
    virtual bool CancelMatch(int userId) = 0;

    // 尝试执行一次匹配（Tick 驱动, SessionServer 定时调用）
    // result: 输出匹配结果
    // 返回: 是否匹配成功
    virtual bool TryMatch(MatchResult& result) = 0;

    // 获取当前排队人数
    virtual int GetQueueSize() const = 0;
};

// ============================================================================
// 跨服通信协议 - GameServer ←→ SessionServer
// ============================================================================
// 使用固定头 + 柔性数组模式
// 注意: 跨服协议结构体保留固定大小数组, 因为它们用于网络序列化,
//       需要确定的内存布局。业务层使用 STL 容器。
// ============================================================================

// --- 协议类型 ---
namespace ProtoType {
    enum Enum {
        // SessionServer → GameServer
        SS2GS_CREATE_ROOM      = 1001,
        SS2GS_PLAYER_JOIN      = 1002,
        SS2GS_PLAYER_LEAVE     = 1003,
        SS2GS_FORCE_CLOSE_ROOM = 1004,

        // GameServer → SessionServer
        GS2SS_ROOM_CREATED     = 2001,
        GS2SS_ROUND_RESULT     = 2002,
        GS2SS_ROOM_CLOSED      = 2003,
        GS2SS_PLAYER_DISCONNECT= 2004
    };
}

// --- 协议头 ---
struct ProtoHeader {
    int     protoType;      // ProtoType::Enum
    int     roomId;         // 房间ID
    int     timestamp;      // 时间戳
    int     dataLength;     // 后续数据长度(字节)

    ProtoHeader()
        : protoType(0), roomId(0), timestamp(0), dataLength(0)
    {}
};

// --- SessionServer → GameServer: 创建房间 ---
struct SS2GS_CreateRoom {
    ProtoHeader header;
    int     gameMode;       // 游戏模式
    int     playerCount;    // 玩家数量

    // 柔性数组: 玩家信息 (网络协议, 保留固定大小)
    struct PlayerEntry {
        int userId;
        int rating;
        int seatIdx;        // 座位号 0-3

        PlayerEntry() : userId(0), rating(0), seatIdx(0) {}
    };
    PlayerEntry players[MahjongConfig::PLAYER_COUNT]; // 固定上限

    SS2GS_CreateRoom()
        : gameMode(0), playerCount(0)
    {
        header.protoType = ProtoType::SS2GS_CREATE_ROOM;
    }
};

// --- GameServer → SessionServer: 一局结果 ---
struct GS2SS_RoundResult {
    ProtoHeader header;
    int     roundIndex;     // 第几局
    int     winnerUserId;   // 赢家 (-1 流局)
    bool    isZiMo;         // 是否自摸

    struct ScoreEntry {
        int userId;
        int scoreDelta;
        int cumulativeScore;

        ScoreEntry() : userId(0), scoreDelta(0), cumulativeScore(0) {}
    };
    int scoreCount;
    ScoreEntry scores[MahjongConfig::PLAYER_COUNT];

    // 番型
    int fanCount;
    struct FanEntry {
        int fanType;        // FanType::Enum
        int fanValue;

        FanEntry() : fanType(0), fanValue(0) {}
    };
    FanEntry fans[FanType::FAN_TYPE_COUNT];

    GS2SS_RoundResult()
        : roundIndex(0), winnerUserId(-1), isZiMo(false)
        , scoreCount(0), fanCount(0)
    {
        header.protoType = ProtoType::GS2SS_ROUND_RESULT;
    }
};

// --- GameServer → SessionServer: 房间关闭 ---
struct GS2SS_RoomClosed {
    ProtoHeader header;
    int     totalRounds;
    int     reason;         // 0=正常结束, 1=全员断线, 2=超时

    GS2SS_RoomClosed()
        : totalRounds(0), reason(0)
    {
        header.protoType = ProtoType::GS2SS_ROOM_CLOSED;
    }
};

// ============================================================================
// GameServer 客户端请求入口
// ============================================================================
// 客户端 Lua 通过 network 层发送 LuaTable 到服务端,
// GameServer 解析后调用 MahjongRoom 的对应方法.
// ============================================================================

namespace ClientProtocol {
    // 客户端请求类型
    namespace RequestType {
        enum Enum {
            DISCARD         = 1,    // 出牌
            DECLARE_ACTION  = 2,    // 吃碰杠胡/过
            ZI_MO           = 3,    // 自摸
            AN_KONG         = 4,    // 暗杠
            JIA_KONG        = 5,    // 加杠
            READY           = 6,    // 准备
            CHAT            = 7     // 聊天
        };
    }

    // 客户端请求结构体 (从 LuaTable 解析)
    struct ClientRequest {
        RequestType::Enum   type;
        int                 userId;
        int                 tile;           // 牌编码 (出牌/暗杠/加杠)
        int                 action;         // Action::Enum (声明动作)
        ChiOption           chiChoice;      // 吃牌组合
        std::string         chatMessage;    // 聊天消息

        ClientRequest()
            : type(RequestType::DISCARD)
            , userId(0), tile(0), action(0)
        {}
    };
}

// ============================================================================
// GameServerHandler - GameServer 端处理客户端请求
// ============================================================================
class GameServerHandler {
public:
    GameServerHandler();
    ~GameServerHandler();

    // 绑定房间
    void BindRoom(MahjongRoom* room);

    // 处理客户端请求 (核心入口)
    bool OnClientRequest(const ClientProtocol::ClientRequest& req);

    // 处理 SessionServer 创建房间请求
    bool OnCreateRoom(const SS2GS_CreateRoom& msg);

private:
    MahjongRoom* room_;

    // 通过 userId 查找 playerIdx
    int FindPlayerIdx(int userId) const;

    // 禁止拷贝
    GameServerHandler(const GameServerHandler&);
    GameServerHandler& operator=(const GameServerHandler&);
};

#endif // I_MATCH_MANAGER_H
