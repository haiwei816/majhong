// ============================================================================
// MahjongDefs.h - 麻将游戏基础定义头文件
// ============================================================================
//
// 【职责】
//   本文件是整个麻将服务端的"数据字典"，定义了所有模块共享的常量、
//   枚举、编码规则和数据结构。其他所有 .h/.cpp 文件均依赖本文件。
//
// 【设计原则】
//   - 纯数据定义，不包含任何业务逻辑
//   - 所有枚举使用 namespace + enum 模式（C++98 无 enum class）
//   - 内联工具函数仅做编码/解码，无副作用
//
// 【依赖关系】
//   本文件 ← MahjongLogic.h, MahjongPlayer.h, MahjongRoom.h,
//            MahjongAI.h, IMatchManager.h, MahjongConfig.h
//
// 【编译标准】
//   C++98 严格模式（禁止 auto / nullptr / lambda / std::thread）
//   允许使用 C++98 STL 容器（vector, map, string 等）
//
// ============================================================================

#ifndef MAHJONG_DEFS_H
#define MAHJONG_DEFS_H

#include <vector>
#include <map>
#include <string>
#include <cassert>

// ============================================================================
// 花色定义
// ============================================================================
//
// 麻将共 5 种花色：3 种数牌（万、条、筒）+ 2 种字牌（风、箭）。
// 数值用于牌编码公式 code = suit * 100 + value。
//
//   万(WAN)  = 1  →  101~109
//   条(TIAO) = 2  →  201~209
//   筒(TONG) = 3  →  301~309
//   风(FENG) = 4  →  401~404  (东南西北)
//   箭(JIAN) = 5  →  501~503  (中发白)
//
namespace MahjongSuit {
    enum Enum {
        WAN  = 1,   // 万子 (1万~9万)
        TIAO = 2,   // 条子 (1条~9条)
        TONG = 3,   // 筒子 (1筒~9筒)
        FENG = 4,   // 风牌 (东南西北)
        JIAN = 5    // 箭牌 (中发白)
    };
}

// 风牌值：对应 FENG 花色的 value 部分
namespace FengValue {
    enum Enum {
        DONG = 1,   // 东风
        NAN  = 2,   // 南风
        XI   = 3,   // 西风
        BEI  = 4    // 北风
    };
}

// 箭牌值：对应 JIAN 花色的 value 部分
namespace JianValue {
    enum Enum {
        ZHONG = 1,  // 红中
        FA    = 2,  // 发财
        BAI   = 3   // 白板
    };
}

// ============================================================================
// 游戏状态枚举（状态机）
// ============================================================================
//
// 状态流转图:
//
//   WAITING ──→ DEALING ──→ PLAYER_TURN ←──→ CLAIMING
//                                │                │
//                                └───→ ROUND_END ←┘
//
// - WAITING:     房间已创建，等待所有玩家准备
// - DEALING:     正在发牌（瞬时状态，发完即进入 PLAYER_TURN）
// - PLAYER_TURN: 当前玩家已摸牌，等待其出牌或声明暗杠/加杠/自摸
// - CLAIMING:    有玩家打出牌后，其他玩家可以吃/碰/杠/胡，等待所有响应
// - ROUND_END:   一局结束（胡牌或流局），等待开始下一局
//
namespace GameState {
    enum Enum {
        WAITING     = 0,
        DEALING     = 1,
        PLAYER_TURN = 2,
        CLAIMING    = 3,
        ROUND_END   = 4
    };
}

// ============================================================================
// 玩家动作枚举
// ============================================================================
//
// 分为两类：
//   ① 响应动作（别人打出牌时）: PASS / CHI / PONG / KONG / WIN
//   ② 主动动作（自己摸牌后）:   DRAW / DISCARD / AN_KONG / JIA_KONG / WIN(自摸)
//
namespace Action {
    enum Enum {
        PASS     = 0,   // 过 - 放弃响应
        CHI      = 1,   // 吃 - 用手中2张+打出1张组成顺子（仅限下家）
        PONG     = 2,   // 碰 - 用手中2张+打出1张组成刻子
        KONG     = 3,   // 明杠 - 用手中3张+打出1张组成杠
        WIN      = 4,   // 胡 - 和牌（放铳胡 或 自摸）
        DRAW     = 5,   // 摸牌 - 从牌墙取一张（系统动作）
        DISCARD  = 6,   // 出牌 - 打出手中一张牌
        AN_KONG  = 7,   // 暗杠 - 手中4张相同牌直接杠
        JIA_KONG = 8    // 加杠 - 已碰的牌摸到第4张后补杠
    };
}

// ---------------------------------------------------------------------------
// 动作优先级（数值越大优先级越高）
// ---------------------------------------------------------------------------
// 当多个玩家同时响应同一张打出的牌时，按优先级裁决:
//   WIN(10) > KONG(3) = AN_KONG(3) = JIA_KONG(3) > PONG(2) > CHI(1) > PASS(0)
//
// 注意：胡牌优先级远高于其他动作，确保"一炮多响"时胡牌优先。
//
inline int GetActionPriority(Action::Enum act)
{
    switch (act)
    {
    case Action::WIN:      return 10;
    case Action::KONG:     return 3;
    case Action::AN_KONG:  return 3;
    case Action::JIA_KONG: return 3;
    case Action::PONG:     return 2;
    case Action::CHI:      return 1;
    case Action::PASS:     return 0;
    default:               return 0;
    }
}

// ============================================================================
// 副露类型
// ============================================================================
//
// 副露 = 从手牌中亮出的牌组，放在桌面上公开展示。
// 一旦形成副露，这些牌不能再被打出。
//
namespace MeldType {
    enum Enum {
        CHI       = 1,  // 吃 - 顺子 (3张连续数牌)
        PONG      = 2,  // 碰 - 刻子 (3张相同牌)
        MING_KONG = 3,  // 明杠 - 手中3张 + 别人打出1张
        AN_KONG   = 4,  // 暗杠 - 手中4张相同牌（背面朝上）
        JIA_KONG  = 5   // 加杠 - 已碰的基础上加第4张（碰→杠）
    };
}

// ============================================================================
// 全局常量配置
// ============================================================================
//
// 这些是编译期常量，不可通过 XML 配置修改。
// 运行时可调参数见 MahjongConfig.h 的 ConfigLoader。
//
namespace MahjongConfig {
    static const int PLAYER_COUNT   = 4;    // 固定4人麻将
    static const int HAND_SIZE      = 13;   // 初始手牌数（庄家14张含多摸的1张）
    static const int TOTAL_TILES    = 136;  // 一副标准麻将牌总数 (34种×4张)
    static const int MAX_TILE_KINDS = 34;   // 牌种类总数 (9万+9条+9筒+4风+3箭)

    static const int BASE_SCORE     = 8;    // 基础底分（总分 = 底分 × 番数）
    static const int INITIAL_SCORE  = 500;  // 每位玩家初始积分

    // AI 思考时间范围（秒），用于模拟人类思考延迟
    static const float AI_THINK_MIN = 2.0f;
    static const float AI_THINK_MAX = 3.0f;
}

// ============================================================================
// 牌编码工具
// ============================================================================
//
// 【编码规则】
//   code = suit * 100 + value
//
// 【编码表】
//   万: 101~109  (1万~9万)
//   条: 201~209  (1条~9条)
//   筒: 301~309  (1筒~9筒)
//   风: 401~404  (东=1, 南=2, 西=3, 北=4)
//   箭: 501~503  (中=1, 发=2, 白=3)
//
// 【示例】
//   TileCode::Encode(1, 5)  → 105  (5万)
//   TileCode::Encode(4, 1)  → 401  (东风)
//   TileCode::GetSuit(305)  → 3    (筒子)
//   TileCode::GetValue(305) → 5    (5筒)
//
namespace TileCode {

    // 编码：花色 + 数值 → 牌编码
    inline int Encode(int suit, int value)
    {
        return suit * 100 + value;
    }

    // 解码：牌编码 → 花色
    inline int GetSuit(int code)
    {
        return code / 100;
    }

    // 解码：牌编码 → 数值
    inline int GetValue(int code)
    {
        return code % 100;
    }

    // 判断是否为数牌（万/条/筒，花色 1~3）
    inline bool IsNumberTile(int code)
    {
        int suit = code / 100;
        return suit >= 1 && suit <= 3;
    }

    // 判断是否为字牌（风/箭，花色 4~5）
    inline bool IsHonorTile(int code)
    {
        int suit = code / 100;
        return suit >= 4;
    }

    // 验证牌编码是否合法
    inline bool IsValidCode(int code)
    {
        int suit = code / 100;
        int value = code % 100;
        if (suit >= 1 && suit <= 3) return value >= 1 && value <= 9;  // 数牌
        if (suit == 4) return value >= 1 && value <= 4;               // 风牌
        if (suit == 5) return value >= 1 && value <= 3;               // 箭牌
        return false;
    }

    // 获取全部 34 种有效牌编码（万1~9, 条1~9, 筒1~9, 风1~4, 箭1~3）
    // 用于胡牌检测的遍历循环
    inline std::vector<int> GetAllKinds()
    {
        std::vector<int> kinds;
        kinds.reserve(34);
        // 数牌: 3花色 × 9种
        for (int suit = 1; suit <= 3; ++suit)
            for (int val = 1; val <= 9; ++val)
                kinds.push_back(Encode(suit, val));
        // 风牌: 东南西北
        for (int val = 1; val <= 4; ++val)
            kinds.push_back(Encode(MahjongSuit::FENG, val));
        // 箭牌: 中发白
        for (int val = 1; val <= 3; ++val)
            kinds.push_back(Encode(MahjongSuit::JIAN, val));
        return kinds;
    }
}

// ============================================================================
// 番型定义
// ============================================================================
//
// 番型(Fan) = 和牌时满足的特殊牌型，每种番型有对应的番数(倍率)。
// 最终得分 = BASE_SCORE × 所有番数之和。
//
// 【番型一览表】
//   平胡(1番)   - 最基础的和牌形式，无特殊牌型时的兜底
//   自摸(1番)   - 自己摸到的牌完成和牌（非别人打出）
//   碰碰胡(2番) - 手牌+副露全部由刻子/杠+1对子组成，无顺子
//   清一色(4番) - 手牌全部为同一种数牌花色（无字牌）
//   混一色(2番) - 手牌为同一种数牌花色 + 字牌的混合
//   七对子(4番) - 手牌由7个对子组成（无副露）
//   大四喜(8番) - 东南西北四种风牌各成刻子/杠
//   小四喜(6番) - 三种风牌成刻子 + 一种风牌成对子
//   字一色(8番) - 手牌全部为字牌（风牌+箭牌）
//   一条龙(2番) - 同花色包含 1~9 各至少一张
//
// 注意：番型可以叠加（如"清一色+碰碰胡" = 4+2 = 6番）。
//
namespace FanType {
    enum Enum {
        PING_HU    = 0,     // 平胡     (1番)
        ZI_MO      = 1,     // 自摸     (1番)
        PONG_PONG  = 2,     // 碰碰胡   (2番)
        QING_YI_SE = 3,     // 清一色   (4番)
        HUN_YI_SE  = 4,     // 混一色   (2番)
        QI_DUI     = 5,     // 七对子   (4番)
        DA_SI_XI   = 6,     // 大四喜   (8番)
        XIAO_SI_XI = 7,     // 小四喜   (6番)
        ZI_YI_SE   = 8,     // 字一色   (8番)
        QING_LONG  = 9,     // 一条龙   (2番)

        FAN_TYPE_COUNT = 10 // 番型总数（用于数组大小）
    };
}

// ---------------------------------------------------------------------------
// 番型信息结构体
// ---------------------------------------------------------------------------
// 存储番型的名称和番数，组成全局查找表 FAN_TABLE[]。
//
struct FanInfo {
    std::string name;   // 番型中文名（UTF-8编码）
    int         value;  // 番数

    FanInfo() : value(0) {}
    FanInfo(const std::string& n, int v) : name(n), value(v) {}
};

// 全局番型查找表（在 MahjongLogic.cpp 中定义）
// 索引对应 FanType::Enum，例如 FAN_TABLE[FanType::ZI_MO].value == 1
extern const FanInfo FAN_TABLE[];

// ============================================================================
// 副露结构体
// ============================================================================
//
// 记录一组副露（吃/碰/杠）的完整信息。
//
// 【字段说明】
//   type       - 副露类型（MeldType::Enum）
//   tiles      - 组成这组副露的牌编码列表
//                吃/碰: 3张，杠: 4张
//   fromPlayer - 提供牌的玩家索引（-1 表示暗杠，无来源）
//
struct Meld {
    MeldType::Enum      type;
    std::vector<int>    tiles;
    int                 fromPlayer;

    Meld()
        : type(MeldType::CHI)
        , fromPlayer(-1)
    {}
};

// ============================================================================
// 吃牌组合
// ============================================================================
//
// 表示一种吃牌方式的 3 张牌。
// 例如打出 5万(105) 时，可能的吃法:
//   ChiOption(103, 104, 105)  - 用3万4万吃
//   ChiOption(104, 105, 106)  - 用4万6万吃
//   ChiOption(105, 106, 107)  - 用6万7万吃
//
struct ChiOption {
    int tiles[3]; // 固定3张牌（使用固定数组，因为吃牌永远是3张）

    ChiOption() { tiles[0] = tiles[1] = tiles[2] = 0; }
    ChiOption(int a, int b, int c) { tiles[0] = a; tiles[1] = b; tiles[2] = c; }
};

// ============================================================================
// 动作信息结构体
// ============================================================================
//
// 描述一个可执行的动作及其附带信息。
// 用于 MahjongRoom 向客户端/AI 传递"你可以做什么"。
//
// 【字段说明】
//   action     - 动作类型
//   tile       - 关联的牌编码（如吃碰杠的目标牌）
//   chiOptions - 当 action==CHI 时，列出所有可选的吃牌组合
//
struct ActionInfo {
    Action::Enum            action;
    int                     tile;
    std::vector<ChiOption>  chiOptions;

    ActionInfo()
        : action(Action::PASS)
        , tile(0)
    {}
};

// ============================================================================
// 番型计算结果
// ============================================================================
//
// CalcScore() 的返回值，包含所有命中的番型及最终得分。
//
// 【字段说明】
//   fans       - 命中的番型列表（可叠加，如同时命中清一色+碰碰胡）
//   totalFan   - 总番数（所有命中番型的 value 之和）
//   totalScore - 总得分 = BASE_SCORE × totalFan
//
struct FanResult {
    std::vector<FanType::Enum>  fans;
    int                         totalFan;
    int                         totalScore;

    FanResult()
        : totalFan(0)
        , totalScore(0)
    {}
};

// ============================================================================
// Claim 响应结构体
// ============================================================================
//
// 当有玩家打出牌时，其他玩家需要在超时内提交响应（吃/碰/杠/胡/过）。
// 本结构体记录每位玩家的响应内容。
//
// 【字段说明】
//   playerIdx   - 响应者的座位索引
//   action      - 选择的动作
//   chiChoice   - 吃牌时的具体组合（仅 action==CHI 有效）
//   hasResponse - 是否已提交响应（用于判断是否所有人都已响应）
//
struct ClaimResponse {
    int             playerIdx;
    Action::Enum    action;
    ChiOption       chiChoice;
    bool            hasResponse;

    ClaimResponse()
        : playerIdx(-1)
        , action(Action::PASS)
        , hasResponse(false)
    {}
};

// ============================================================================
// 游戏事件数据（观察者模式 - 事件载体）
// ============================================================================
//
// MahjongRoom（被观察者）通过 IGameEventListener 将游戏事件推送给
// GameServerHandler（观察者），后者负责序列化后发送给客户端。
//
// 【事件类型说明】
//   EVT_GAME_START      - 一局开始（携带庄家、牌墙余量）
//   EVT_TURN_START      - 某玩家的回合开始（携带摸到的牌）
//   EVT_TILE_DISCARDED  - 某玩家打出一张牌
//   EVT_CLAIM_AVAILABLE - 有玩家可以吃/碰/杠/胡（通知客户端展示按钮）
//   EVT_ACTION_EXECUTED - 吃/碰/杠动作已执行
//   EVT_PLAYER_WIN      - 有玩家和牌（携带番型结果和分数变化）
//   EVT_DRAW_GAME       - 流局（牌墙摸完无人和牌）
//   EVT_SCORE_UPDATE    - 积分变化通知
//
struct GameEventData {
    enum EventType {
        EVT_GAME_START = 0,
        EVT_TURN_START,
        EVT_TILE_DISCARDED,
        EVT_CLAIM_AVAILABLE,
        EVT_ACTION_EXECUTED,
        EVT_PLAYER_WIN,
        EVT_DRAW_GAME,
        EVT_SCORE_UPDATE
    };

    EventType   type;           // 事件类型
    int         playerIdx;      // 相关玩家索引
    int         tile;           // 相关牌编码
    int         drawnTile;      // 摸到的牌（EVT_TURN_START 使用）
    int         dealer;         // 庄家索引（EVT_GAME_START 使用）
    int         wallRemaining;  // 牌墙剩余（EVT_GAME_START 使用）
    bool        isZiMo;         // 是否自摸（EVT_PLAYER_WIN 使用）
    FanResult   fanResult;      // 番型结果（EVT_PLAYER_WIN 使用）
    int         scoreDeltas[MahjongConfig::PLAYER_COUNT]; // 各玩家分数变化

    GameEventData()
        : type(EVT_GAME_START)
        , playerIdx(-1)
        , tile(0)
        , drawnTile(0)
        , dealer(0)
        , wallRemaining(0)
        , isZiMo(false)
    {
        for (int i = 0; i < MahjongConfig::PLAYER_COUNT; ++i)
            scoreDeltas[i] = 0;
    }
};

// ============================================================================
// 游戏事件监听器接口（观察者模式 - 抽象观察者）
// ============================================================================
//
// GameServerHandler 实现此接口，注册到 MahjongRoom 上。
// 当游戏状态变化时，MahjongRoom 调用 OnGameEvent() 通知观察者。
//
class IGameEventListener {
public:
    virtual ~IGameEventListener() {}
    virtual void OnGameEvent(const GameEventData& evt) = 0;
};

#endif // MAHJONG_DEFS_H
