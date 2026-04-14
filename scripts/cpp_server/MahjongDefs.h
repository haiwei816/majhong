// ============================================================================
// MahjongDefs.h - 麻将常量、枚举、牌编码、番型、配置定义
// ============================================================================
// C++98 严格模式, 禁止 auto / nullptr / lambda / std::thread
// 允许使用 C++98 STL 容器 (vector, map, string, etc.)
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
namespace MahjongSuit {
    enum Enum {
        WAN  = 1,   // 万
        TIAO = 2,   // 条
        TONG = 3,   // 筒
        FENG = 4,   // 风
        JIAN = 5    // 箭（中发白）
    };
}

// 风牌值
namespace FengValue {
    enum Enum {
        DONG = 1,   // 东
        NAN  = 2,   // 南
        XI   = 3,   // 西
        BEI  = 4    // 北
    };
}

// 箭牌值
namespace JianValue {
    enum Enum {
        ZHONG = 1,  // 中
        FA    = 2,  // 发
        BAI   = 3   // 白
    };
}

// ============================================================================
// 游戏状态枚举
// ============================================================================
namespace GameState {
    enum Enum {
        WAITING     = 0,    // 等待开始
        DEALING     = 1,    // 发牌中
        PLAYER_TURN = 2,    // 玩家回合（摸牌后等待出牌）
        CLAIMING    = 3,    // 等待吃碰杠胡响应
        ROUND_END   = 4     // 一局结束
    };
}

// ============================================================================
// 玩家动作枚举
// ============================================================================
namespace Action {
    enum Enum {
        PASS     = 0,   // 过
        CHI      = 1,   // 吃
        PONG     = 2,   // 碰
        KONG     = 3,   // 明杠
        WIN      = 4,   // 胡
        DRAW     = 5,   // 摸牌
        DISCARD  = 6,   // 出牌
        AN_KONG  = 7,   // 暗杠
        JIA_KONG = 8    // 加杠
    };
}

// 动作优先级（数值越大优先级越高）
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
namespace MeldType {
    enum Enum {
        CHI       = 1,  // 吃（顺子）
        PONG      = 2,  // 碰（刻子）
        MING_KONG = 3,  // 明杠
        AN_KONG   = 4,  // 暗杠
        JIA_KONG  = 5   // 加杠
    };
}

// ============================================================================
// 常量配置
// ============================================================================
namespace MahjongConfig {
    static const int PLAYER_COUNT   = 4;
    static const int HAND_SIZE      = 13;   // 初始手牌数
    static const int TOTAL_TILES    = 136;  // 一副牌总数
    static const int MAX_TILE_KINDS = 34;   // 牌种类总数

    static const int BASE_SCORE     = 8;    // 基础底分
    static const int INITIAL_SCORE  = 500;  // 初始分数

    static const float AI_THINK_MIN;        // 在 cpp 定义
    static const float AI_THINK_MAX;        // 在 cpp 定义
}

// ============================================================================
// 牌编码工具 (suit * 100 + value)
// 万: 101-109, 条: 201-209, 筒: 301-309, 风: 401-404, 箭: 501-503
// ============================================================================
namespace TileCode {

    inline int Encode(int suit, int value)
    {
        return suit * 100 + value;
    }

    inline int GetSuit(int code)
    {
        return code / 100;
    }

    inline int GetValue(int code)
    {
        return code % 100;
    }

    inline bool IsNumberTile(int code)
    {
        int suit = code / 100;
        return suit >= 1 && suit <= 3;
    }

    inline bool IsHonorTile(int code)
    {
        int suit = code / 100;
        return suit >= 4;
    }

    inline bool IsValidCode(int code)
    {
        int suit = code / 100;
        int value = code % 100;
        if (suit >= 1 && suit <= 3) return value >= 1 && value <= 9;
        if (suit == 4) return value >= 1 && value <= 4;
        if (suit == 5) return value >= 1 && value <= 3;
        return false;
    }

    // 获取所有34种有效牌编码
    inline std::vector<int> GetAllKinds()
    {
        std::vector<int> kinds;
        kinds.reserve(34);
        for (int suit = 1; suit <= 3; ++suit)
            for (int val = 1; val <= 9; ++val)
                kinds.push_back(Encode(suit, val));
        for (int val = 1; val <= 4; ++val)
            kinds.push_back(Encode(MahjongSuit::FENG, val));
        for (int val = 1; val <= 3; ++val)
            kinds.push_back(Encode(MahjongSuit::JIAN, val));
        return kinds;
    }
}

// ============================================================================
// 番型定义
// ============================================================================
namespace FanType {
    enum Enum {
        PING_HU    = 0,     // 平胡
        ZI_MO      = 1,     // 自摸
        PONG_PONG  = 2,     // 碰碰胡
        QING_YI_SE = 3,     // 清一色
        HUN_YI_SE  = 4,     // 混一色
        QI_DUI     = 5,     // 七对子
        DA_SI_XI   = 6,     // 大四喜
        XIAO_SI_XI = 7,     // 小四喜
        ZI_YI_SE   = 8,     // 字一色
        QING_LONG  = 9,     // 一条龙

        FAN_TYPE_COUNT = 10
    };
}

// 番型信息
struct FanInfo {
    std::string name;
    int         value;

    FanInfo() : value(0) {}
    FanInfo(const std::string& n, int v) : name(n), value(v) {}
};

// 全局番型表（在 cpp 中定义）
extern const FanInfo FAN_TABLE[];

// ============================================================================
// 副露结构体
// ============================================================================
struct Meld {
    MeldType::Enum      type;
    std::vector<int>    tiles;      // 组成牌（吃/碰3张, 杠4张）
    int                 fromPlayer; // 来源玩家索引（-1表示暗杠无来源）

    Meld()
        : type(MeldType::CHI)
        , fromPlayer(-1)
    {}
};

// ============================================================================
// 吃牌组合
// ============================================================================
struct ChiOption {
    int tiles[3];

    ChiOption() { tiles[0] = tiles[1] = tiles[2] = 0; }
    ChiOption(int a, int b, int c) { tiles[0] = a; tiles[1] = b; tiles[2] = c; }
};

// ============================================================================
// 动作信息结构体
// ============================================================================
struct ActionInfo {
    Action::Enum            action;
    int                     tile;       // 关联的牌
    std::vector<ChiOption>  chiOptions; // 吃牌选项

    ActionInfo()
        : action(Action::PASS)
        , tile(0)
    {}
};

// ============================================================================
// 番型结果
// ============================================================================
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
// Claim 响应（玩家对打出牌的声明）
// ============================================================================
struct ClaimResponse {
    int             playerIdx;
    Action::Enum    action;
    ChiOption       chiChoice;    // 吃牌组合（仅吃牌有效）
    bool            hasResponse;

    ClaimResponse()
        : playerIdx(-1)
        , action(Action::PASS)
        , hasResponse(false)
    {}
};

// ============================================================================
// 事件数据 - 用于 GameServer → 客户端通知
// ============================================================================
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

    EventType   type;
    int         playerIdx;
    int         tile;
    int         drawnTile;
    int         dealer;
    int         wallRemaining;
    bool        isZiMo;
    FanResult   fanResult;
    int         scoreDeltas[MahjongConfig::PLAYER_COUNT];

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
// 事件回调接口（观察者模式）
// ============================================================================
class IGameEventListener {
public:
    virtual ~IGameEventListener() {}
    virtual void OnGameEvent(const GameEventData& evt) = 0;
};

#endif // MAHJONG_DEFS_H
