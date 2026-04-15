// ============================================================================
// Mahjong.h - 麻将游戏服务端 · 合并头文件
// ============================================================================
//
// 本文件将原先拆分的 7 个头文件合并为一个，方便集成到生产服务器。
//
// 【合并来源】（按依赖顺序排列）
//   1. MahjongDefs.h     → 基础定义：枚举、常量、牌编码、数据结构
//   2. MahjongLogic.h    → 核心算法：牌墙操作、胡牌检测、番型计算
//   3. MahjongPlayer.h   → 玩家状态结构体 & 得分结算
//   4. MahjongAI.h       → AI 策略：出牌选择、吃碰杠胡响应
//   5. MahjongConfig.h   → XML 配置加载器
//   6. MahjongRoom.h     → 房间对象：状态机、回合管理
//   7. IMatchManager.h   → 匹配管理接口 & 跨服协议 & 请求处理器
//
// 【类型约定】
//   uint32  = unsigned int      → 通用无符号整数（牌编码、索引、计数等）
//   int32   = int               → 有符号整数（分数变化、可为负值的量）
//   uint64  = unsigned long long → 所有 ID 类型（userId, roomId 等）
//
// 【哨兵常量】
//   INVALID_INDEX = 0xFFFFFFFF  → 无效的 uint32 索引（替代原先的 -1）
//   INVALID_TILE  = 0           → 无效的牌编码（0 不是合法牌，合法范围 101~503）
//
// 【编译标准】
//   C++98 严格模式（禁止 auto / nullptr / lambda / std::thread）
//   允许使用 C++98 STL 容器（vector, map, string 等）
//
// ============================================================================

#ifndef MAHJONG_H
#define MAHJONG_H

#include <vector>
#include <map>
#include <string>
#include <cassert>

// ============================================================================
// 自定义类型定义
// ============================================================================
typedef unsigned int        uint32;     // 通用无符号 32 位整数
typedef int                 int32;      // 有符号 32 位整数（用于分数等可负值）
typedef unsigned long long  uint64;     // 无符号 64 位整数（用于所有 ID）

// ============================================================================
// 哨兵常量
// ============================================================================
static const uint32 INVALID_INDEX = 0xFFFFFFFF;  // 无效索引（替代 -1）
static const uint32 INVALID_TILE  = 0;           // 无效牌编码（0 不是合法牌）


// ############################################################################
//
//  第一部分: MahjongDefs — 基础定义
//
// ############################################################################

// ============================================================================
// 花色定义
// ============================================================================
//
// 数值用于牌编码公式 code = suit * 100 + value
//   万(WAN)  = 1 → 101~109    条(TIAO) = 2 → 201~209
//   筒(TONG) = 3 → 301~309    风(FENG) = 4 → 401~404
//   箭(JIAN) = 5 → 501~503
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

// 风牌值
namespace FengValue {
    enum Enum {
        DONG = 1,   // 东风
        NAN  = 2,   // 南风
        XI   = 3,   // 西风
        BEI  = 4    // 北风
    };
}

// 箭牌值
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
//   WAITING ──→ DEALING ──→ PLAYER_TURN ←──→ CLAIMING
//                                │                │
//                                └───→ ROUND_END ←┘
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
namespace Action {
    enum Enum {
        PASS     = 0,   // 过
        CHI      = 1,   // 吃
        PONG     = 2,   // 碰
        KONG     = 3,   // 明杠
        WIN      = 4,   // 胡
        DRAW     = 5,   // 摸牌（系统动作）
        DISCARD  = 6,   // 出牌
        AN_KONG  = 7,   // 暗杠
        JIA_KONG = 8    // 加杠
    };
}

// ---------------------------------------------------------------------------
// 动作优先级
// ---------------------------------------------------------------------------
// WIN(10) > KONG(3) = AN_KONG(3) = JIA_KONG(3) > PONG(2) > CHI(1) > PASS(0)
inline uint32 GetActionPriority(Action::Enum act)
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
        CHI       = 1,  // 吃 — 顺子
        PONG      = 2,  // 碰 — 刻子
        MING_KONG = 3,  // 明杠
        AN_KONG   = 4,  // 暗杠
        JIA_KONG  = 5   // 加杠
    };
}

// ============================================================================
// 全局常量
// ============================================================================
namespace MahjongConfig {
    static const uint32 PLAYER_COUNT   = 4;     // 固定 4 人麻将
    static const uint32 HAND_SIZE      = 13;    // 初始手牌数
    static const uint32 TOTAL_TILES    = 136;   // 一副麻将牌总数 (34种×4张)
    static const uint32 MAX_TILE_KINDS = 34;    // 牌种类总数

    static const uint32 BASE_SCORE     = 8;     // 基础底分（总分 = 底分 × 番数）
    static const uint32 INITIAL_SCORE  = 500;   // 每位玩家初始积分

    // AI 思考时间范围（秒）
    static const float AI_THINK_MIN;            // 2.0f — 定义在 Mahjong.cpp
    static const float AI_THINK_MAX;            // 3.0f — 定义在 Mahjong.cpp
}

// ============================================================================
// 牌编码工具
// ============================================================================
//
// 编码规则：code = suit * 100 + value
//   万: 101~109   条: 201~209   筒: 301~309
//   风: 401~404   箭: 501~503
//
namespace TileCode {

    inline uint32 Encode(uint32 suit, uint32 value)
    {
        return suit * 100 + value;
    }

    inline uint32 GetSuit(uint32 code)
    {
        return code / 100;
    }

    inline uint32 GetValue(uint32 code)
    {
        return code % 100;
    }

    inline bool IsNumberTile(uint32 code)
    {
        uint32 suit = code / 100;
        return suit >= 1 && suit <= 3;
    }

    inline bool IsHonorTile(uint32 code)
    {
        uint32 suit = code / 100;
        return suit >= 4;
    }

    inline bool IsValidCode(uint32 code)
    {
        uint32 suit = code / 100;
        uint32 value = code % 100;
        if (suit >= 1 && suit <= 3) return value >= 1 && value <= 9;
        if (suit == 4) return value >= 1 && value <= 4;
        if (suit == 5) return value >= 1 && value <= 3;
        return false;
    }

    /// 获取全部 34 种有效牌编码
    inline std::vector<uint32> GetAllKinds()
    {
        std::vector<uint32> kinds;
        kinds.reserve(34);
        for (uint32 suit = 1; suit <= 3; ++suit)
            for (uint32 val = 1; val <= 9; ++val)
                kinds.push_back(Encode(suit, val));
        for (uint32 val = 1; val <= 4; ++val)
            kinds.push_back(Encode(MahjongSuit::FENG, val));
        for (uint32 val = 1; val <= 3; ++val)
            kinds.push_back(Encode(MahjongSuit::JIAN, val));
        return kinds;
    }
}

// ============================================================================
// 番型定义
// ============================================================================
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

        FAN_TYPE_COUNT = 10
    };
}

// ---------------------------------------------------------------------------
// 番型信息结构体
// ---------------------------------------------------------------------------
struct FanInfo {
    std::string name;       // 番型中文名
    uint32      value;      // 番数

    FanInfo() : value(0) {}
    FanInfo(const std::string& n, uint32 v) : name(n), value(v) {}
};

// 全局番型查找表（在 Mahjong.cpp 中定义）
extern const FanInfo FAN_TABLE[];

// ============================================================================
// 副露结构体
// ============================================================================
struct Meld {
    MeldType::Enum          type;
    std::vector<uint32>     tiles;          // 牌编码列表
    uint32                  fromPlayer;     // 提供牌的玩家索引（INVALID_INDEX = 暗杠）

    Meld()
        : type(MeldType::CHI)
        , fromPlayer(INVALID_INDEX)
    {}
};

// ============================================================================
// 吃牌组合
// ============================================================================
struct ChiOption {
    uint32 tiles[3];

    ChiOption() { tiles[0] = tiles[1] = tiles[2] = 0; }
    ChiOption(uint32 a, uint32 b, uint32 c) { tiles[0] = a; tiles[1] = b; tiles[2] = c; }
};

// ============================================================================
// 动作信息结构体
// ============================================================================
struct ActionInfo {
    Action::Enum                action;
    uint32                      tile;
    std::vector<ChiOption>      chiOptions;

    ActionInfo()
        : action(Action::PASS)
        , tile(0)
    {}
};

// ============================================================================
// 番型计算结果
// ============================================================================
struct FanResult {
    std::vector<FanType::Enum>  fans;
    uint32                      totalFan;       // 总番数
    uint32                      totalScore;     // 总得分

    FanResult()
        : totalFan(0)
        , totalScore(0)
    {}
};

// ============================================================================
// Claim 响应结构体
// ============================================================================
struct ClaimResponse {
    uint32          playerIdx;      // 响应者座位索引
    Action::Enum    action;
    ChiOption       chiChoice;
    bool            hasResponse;

    ClaimResponse()
        : playerIdx(INVALID_INDEX)
        , action(Action::PASS)
        , hasResponse(false)
    {}
};

// ============================================================================
// 游戏事件数据（观察者模式 — 事件载体）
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
    uint32      playerIdx;          // 相关玩家索引
    uint32      tile;               // 相关牌编码
    uint32      drawnTile;          // 摸到的牌
    uint32      dealer;             // 庄家索引
    uint32      wallRemaining;      // 牌墙剩余
    bool        isZiMo;
    FanResult   fanResult;
    int32       scoreDeltas[MahjongConfig::PLAYER_COUNT]; // 各玩家分数变化（可为负）

    GameEventData()
        : type(EVT_GAME_START)
        , playerIdx(INVALID_INDEX)
        , tile(0)
        , drawnTile(0)
        , dealer(0)
        , wallRemaining(0)
        , isZiMo(false)
    {
        for (uint32 i = 0; i < MahjongConfig::PLAYER_COUNT; ++i)
            scoreDeltas[i] = 0;
    }
};

// ============================================================================
// 游戏事件监听器接口
// ============================================================================
class IGameEventListener {
public:
    virtual ~IGameEventListener() {}
    virtual void OnGameEvent(const GameEventData& evt) = 0;
};


// ############################################################################
//
//  第二部分: MahjongLogic — 核心算法
//
// ############################################################################

// ============================================================================
// TileWall — 牌墙操作
// ============================================================================
namespace TileWall {
    /// 创建 136 张麻将牌
    std::vector<uint32> Create();

    /// Fisher-Yates 洗牌
    void Shuffle(std::vector<uint32>& tiles);

    /// 从牌墙尾部摸牌，牌墙为空返回 INVALID_TILE(0)
    uint32 Draw(std::vector<uint32>& wall);

    /// 手牌升序排序
    void SortHand(std::vector<uint32>& hand);

    /// 移除手牌中一张指定牌
    bool RemoveFromHand(std::vector<uint32>& hand, uint32 tileCode);

    /// 统计手牌中每种牌的数量
    std::map<uint32, uint32> CountTiles(const std::vector<uint32>& hand);
}

// ============================================================================
// WinCheck — 胡牌检测
// ============================================================================
namespace WinCheck {
    bool CanWin(const std::vector<uint32>& hand);
    bool CheckStandardWin(std::map<uint32, uint32>& counts);
    bool CheckSevenPairs(const std::map<uint32, uint32>& counts, uint32 totalCount);
    bool RemoveMelds(std::map<uint32, uint32>& counts,
                     const std::vector<uint32>& allKinds, uint32 startIdx);
    std::vector<uint32> GetListening(const std::vector<uint32>& hand);
}

// ============================================================================
// MeldCheck — 吃碰杠判断
// ============================================================================
namespace MeldCheck {
    std::vector<ChiOption> CanChi(const std::vector<uint32>& hand, uint32 tile);
    bool CanPong(const std::vector<uint32>& hand, uint32 tile);
    bool CanMingKong(const std::vector<uint32>& hand, uint32 tile);
    std::vector<uint32> CanAnKong(const std::vector<uint32>& hand);
    std::vector<uint32> CanJiaKong(const std::vector<uint32>& hand,
                                    const std::vector<Meld>& melds);
}

// ============================================================================
// FanCalc — 番型计算
// ============================================================================
namespace FanCalc {
    FanResult CalcScore(const std::vector<uint32>& hand,
                        const std::vector<Meld>& melds,
                        uint32 winTile, bool isZiMo);

    bool IsPongPong(const std::vector<uint32>& hand,
                    const std::vector<Meld>& melds);
    bool IsQingYiSe(const std::vector<uint32>& tiles);
    bool IsHunYiSe(const std::vector<uint32>& tiles);
    bool IsZiYiSe(const std::vector<uint32>& tiles);
    bool IsDaSiXi(const std::vector<uint32>& hand,
                  const std::vector<Meld>& melds);
    bool IsXiaoSiXi(const std::vector<uint32>& hand,
                    const std::vector<Meld>& melds);
    bool IsQingLong(const std::vector<uint32>& hand,
                    const std::vector<Meld>& melds);
}


// ############################################################################
//
//  第三部分: MahjongPlayer — 玩家状态 & 得分结算
//
// ############################################################################

// ============================================================================
// MahjongPlayer 结构体
// ============================================================================
struct MahjongPlayer {

    // --- 身份信息 ---
    uint32  playerIdx;          ///< 座位索引 (0-3)
    uint32  wind;               ///< 座风: 1=东, 2=南, 3=西, 4=北
    bool    isHuman;            ///< 是否真人玩家
    uint64  userId;             ///< 外部用户ID（uint64）

    // --- 牌面数据（每局重置） ---
    std::vector<uint32> hand;       ///< 手牌
    std::vector<Meld>   melds;      ///< 副露列表
    std::vector<uint32> discards;   ///< 弃牌列表

    // --- 积分（可为负，使用 int32） ---
    int32   score;              ///< 当局积分变化
    int32   cumulativeScore;    ///< 累计积分

    // --- 状态标记 ---
    bool    isReady;
    bool    isConnected;
    bool    hasDeclared;

    MahjongPlayer()
    {
        Reset();
    }

    void Reset()
    {
        playerIdx = 0;
        wind = 0;
        isHuman = false;
        userId = 0ULL;

        hand.clear();
        melds.clear();
        discards.clear();

        score = (int32)MahjongConfig::INITIAL_SCORE;
        cumulativeScore = (int32)MahjongConfig::INITIAL_SCORE;

        isReady = false;
        isConnected = false;
        hasDeclared = false;
    }

    void ResetRound()
    {
        hand.clear();
        melds.clear();
        discards.clear();
        score = 0;
        hasDeclared = false;
    }

    void AddTile(uint32 tileCode)
    {
        hand.push_back(tileCode);
    }

    bool RemoveTile(uint32 tileCode)
    {
        return TileWall::RemoveFromHand(hand, tileCode);
    }

    void SortHand()
    {
        TileWall::SortHand(hand);
    }

    void AddDiscard(uint32 tileCode)
    {
        discards.push_back(tileCode);
    }

    void AddMeld(const Meld& meld)
    {
        melds.push_back(meld);
    }

    /// 碰升级为加杠
    bool UpgradePongToKong(uint32 tileCode)
    {
        for (size_t i = 0; i < melds.size(); ++i)
        {
            if (melds[i].type == MeldType::PONG
                && !melds[i].tiles.empty()
                && melds[i].tiles[0] == tileCode)
            {
                melds[i].type = MeldType::JIA_KONG;
                melds[i].tiles.push_back(tileCode);
                return true;
            }
        }
        return false;
    }
};

// ============================================================================
// ScoreSettlement — 得分结算
// ============================================================================
struct ScoreSettlement {
    int32   deltas[MahjongConfig::PLAYER_COUNT];    ///< 分数变化（正=得, 负=扣）
    uint32  winnerIdx;                               ///< 赢家索引（INVALID_INDEX = 流局）
    uint32  loserIdx;                                ///< 放铳者索引（INVALID_INDEX = 自摸/流局）
    bool    isZiMo;
    FanResult fanResult;

    ScoreSettlement()
        : winnerIdx(INVALID_INDEX)
        , loserIdx(INVALID_INDEX)
        , isZiMo(false)
    {
        for (uint32 i = 0; i < MahjongConfig::PLAYER_COUNT; ++i)
            deltas[i] = 0;
    }

    /// 放铳结算
    void CalcDiscardWin(uint32 winner, uint32 loser, uint32 totalScore)
    {
        winnerIdx = winner;
        loserIdx = loser;
        isZiMo = false;
        for (uint32 i = 0; i < MahjongConfig::PLAYER_COUNT; ++i)
            deltas[i] = 0;
        deltas[winner] = (int32)totalScore;
        deltas[loser]  = -(int32)totalScore;
    }

    /// 自摸结算（三家均摊）
    void CalcZiMoWin(uint32 winner, uint32 totalScore, uint32 playerCount)
    {
        winnerIdx = winner;
        loserIdx = INVALID_INDEX;
        isZiMo = true;
        for (uint32 i = 0; i < MahjongConfig::PLAYER_COUNT; ++i)
            deltas[i] = 0;

        int32 perPlayer = (int32)(totalScore / (playerCount - 1));

        for (uint32 i = 0; i < playerCount; ++i)
        {
            if (i != winner)
            {
                deltas[i] = -perPlayer;
            }
        }
        // 赢家得分 = 所有输家扣分之和的绝对值
        deltas[winner] = 0;
        for (uint32 i = 0; i < playerCount; ++i)
        {
            if (i != winner) deltas[winner] -= deltas[i];
        }
    }

    /// 流局
    void CalcDrawGame()
    {
        winnerIdx = INVALID_INDEX;
        loserIdx = INVALID_INDEX;
        isZiMo = false;
        for (uint32 i = 0; i < MahjongConfig::PLAYER_COUNT; ++i)
            deltas[i] = 0;
    }
};


// ############################################################################
//
//  第四部分: MahjongAI — AI 策略
//
// ############################################################################

namespace MahjongAI {

    /// 选择要打出的牌，手牌为空返回 INVALID_TILE(0)
    uint32 ChooseDiscard(const std::vector<uint32>& hand,
                         const std::vector<Meld>& melds);

    /// 响应他人出牌（吃/碰/杠/胡/过）
    bool DecideClaimAction(const std::vector<uint32>& hand,
                           const std::vector<Meld>& melds,
                           uint32 tile,
                           const std::vector<ActionInfo>& availableActions,
                           Action::Enum& chosenAction,
                           ChiOption& chosenChi);

    /// 摸牌后决策（自摸/暗杠/加杠）
    Action::Enum DecideDrawAction(const std::vector<uint32>& hand,
                                  const std::vector<Meld>& melds,
                                  const std::vector<ActionInfo>& availableActions,
                                  uint32& outTile);

    /// 评估单张保留价值（可为负，使用 int32）
    int32 EvalTileKeepValue(uint32 code, const std::map<uint32, uint32>& counts,
                            const std::vector<uint32>& hand,
                            const std::vector<Meld>& melds);

    /// 是否值得碰
    bool ShouldPong(const std::vector<uint32>& hand,
                    const std::vector<Meld>& melds,
                    uint32 tile);

    /// 选择最佳吃法
    bool ChooseBestChi(const std::vector<uint32>& hand,
                       const std::vector<Meld>& melds,
                       uint32 tile,
                       const std::vector<ChiOption>& chiOptions,
                       ChiOption& bestChi);
}


// ############################################################################
//
//  第五部分: MahjongConfig — XML 配置加载器
//
// ############################################################################

// ============================================================================
// FanConfigEntry — 番型配置条目
// ============================================================================
struct FanConfigEntry {
    uint32      fanType;        // FanType::Enum
    std::string name;
    uint32      value;          // 番数
    bool        enabled;

    FanConfigEntry()
        : fanType(0), value(0), enabled(true)
    {}
};

// ============================================================================
// GameParamConfig — 游戏参数配置
// ============================================================================
struct GameParamConfig {
    uint32  baseScore;          // 基础底分（默认 8）
    uint32  initialScore;       // 初始积分（默认 500）
    uint32  turnTimeoutSec;     // 出牌超时（默认 15 秒）
    uint32  claimTimeoutSec;    // 响应超时（默认 15 秒）
    uint32  maxRounds;          // 最大局数（默认 0 = 无限）
    float   aiThinkMin;         // AI 最短思考时间（默认 2.0 秒）
    float   aiThinkMax;         // AI 最长思考时间（默认 3.0 秒）
    bool    allowChi;           // 是否允许吃牌
    bool    allowJiaKong;       // 是否允许加杠

    GameParamConfig()
        : baseScore(8)
        , initialScore(500)
        , turnTimeoutSec(15)
        , claimTimeoutSec(15)
        , maxRounds(0)
        , aiThinkMin(2.0f)
        , aiThinkMax(3.0f)
        , allowChi(true)
        , allowJiaKong(true)
    {}
};

// ============================================================================
// ConfigLoader — 配置管理器
// ============================================================================
class ConfigLoader {
public:
    ConfigLoader();
    ~ConfigLoader();

    bool LoadFromFile(const char* xmlPath);

    const GameParamConfig& GetGameParams() const { return gameParams_; }
    const std::vector<FanConfigEntry>& GetFanEntries() const { return fanEntries_; }

    bool IsFanEnabled(uint32 fanType) const;
    uint32 GetFanValue(uint32 fanType) const;

private:
    GameParamConfig                 gameParams_;
    std::vector<FanConfigEntry>     fanEntries_;

    bool ParseGameParams(const std::string& xmlContent);
    bool ParseFanConfig(const std::string& xmlContent);

    static bool ExtractTagInt(const std::string& xml, const std::string& tag, uint32& outVal);
    static bool ExtractTagFloat(const std::string& xml, const std::string& tag, float& outVal);
    static bool ExtractTagBool(const std::string& xml, const std::string& tag, bool& outVal);
    static bool ExtractTagStr(const std::string& xml, const std::string& tag, std::string& outStr);

    ConfigLoader(const ConfigLoader&);
    ConfigLoader& operator=(const ConfigLoader&);
};


// ############################################################################
//
//  第六部分: MahjongRoom — 房间状态机
//
// ############################################################################

class MahjongRoom {
public:
    MahjongRoom();
    ~MahjongRoom();

    /// 初始化房间
    void Init(uint32 playerCount, IGameEventListener* listener);
    /// 设置玩家信息
    void SetPlayerInfo(uint32 idx, uint64 userId, bool isHuman);

    /// 开始一局
    void StartRound();

    /// 玩家出牌
    bool OnDiscard(uint32 playerIdx, uint32 tileCode);
    /// 玩家提交响应
    bool OnDeclareAction(uint32 playerIdx, Action::Enum action,
                         const ChiOption& chiChoice);
    /// 自摸
    bool OnZiMo(uint32 playerIdx);
    /// 暗杠
    bool OnAnKong(uint32 playerIdx, uint32 tileCode);
    /// 加杠
    bool OnJiaKong(uint32 playerIdx, uint32 tileCode);

    // --- 查询接口 ---
    std::vector<ActionInfo> GetAvailableActions(uint32 playerIdx);
    uint32 GetWallRemaining() const { return (uint32)wall_.size(); }
    GameState::Enum GetState() const { return state_; }
    uint32 GetCurrentPlayer() const { return currentPlayer_; }
    const MahjongPlayer& GetPlayer(uint32 idx) const { return players_[idx]; }
    uint32 GetDealer() const { return dealer_; }
    const ScoreSettlement& GetLastSettlement() const { return lastSettlement_; }

    // --- AI 辅助查询 ---
    uint32 GetDiscardTile() const { return discardTile_; }
    uint32 GetDiscardPlayer() const { return discardPlayer_; }
    uint32 GetDrawnTile() const { return drawnTile_; }

private:
    GameState::Enum state_;
    uint32  playerCount_;
    uint32  currentPlayer_;
    uint32  dealer_;
    uint32  turnCount_;

    std::vector<uint32> wall_;
    MahjongPlayer players_[MahjongConfig::PLAYER_COUNT];

    uint32  discardTile_;
    uint32  discardPlayer_;         // INVALID_INDEX 表示无
    uint32  drawnTile_;

    std::map<uint32, bool>                          hasPendingClaim_;
    std::map<uint32, ClaimResponse>                 claimResponses_;
    std::map<uint32, std::vector<ActionInfo> >      pendingActions_;

    ScoreSettlement lastSettlement_;
    IGameEventListener* listener_;

    void Notify(const GameEventData& evt);
    void CheckClaims(uint32 tile, uint32 discarderIdx);
    void ResolveClaims();
    void ExecuteAction(uint32 playerIdx, Action::Enum action,
                       const ChiOption& chiChoice);
    void NextTurn();
    void SettleWin(uint32 winnerIdx, uint32 winTile, bool isZiMo);
    void SettleDrawGame();

    MahjongRoom(const MahjongRoom&);
    MahjongRoom& operator=(const MahjongRoom&);
};


// ############################################################################
//
//  第七部分: IMatchManager — 匹配系统 & 跨服协议 & 请求处理器
//
// ############################################################################

// 前向声明
struct LuaTable;

// ============================================================================
// 匹配系统
// ============================================================================

struct MatchRequest {
    uint64      userId;         // uint64 — 玩家ID
    uint32      rating;         // ELO 评分
    uint32      gameMode;       // 0=快速赛, 1=排位赛, 2=好友房
    uint32      requestTime;    // 请求时间戳
    std::string nickname;

    MatchRequest()
        : userId(0ULL), rating(0), gameMode(0), requestTime(0)
    {}
};

struct MatchPlayerInfo {
    uint64      userId;         // uint64 — 玩家ID
    uint32      rating;
    uint32      seatIdx;        // 座位号 0-3
    std::string nickname;

    MatchPlayerInfo()
        : userId(0ULL), rating(0), seatIdx(0)
    {}
};

struct MatchResult {
    uint64                          roomId;     // uint64 — 房间ID
    std::vector<MatchPlayerInfo>    players;
    bool                            success;

    MatchResult()
        : roomId(0ULL), success(false)
    {}
};

// ============================================================================
// IMatchManager 接口
// ============================================================================
class IMatchManager {
public:
    virtual ~IMatchManager() {}
    virtual bool RequestMatch(const MatchRequest& req) = 0;
    virtual bool CancelMatch(uint64 userId) = 0;
    virtual bool TryMatch(MatchResult& result) = 0;
    virtual uint32 GetQueueSize() const = 0;
};

// ============================================================================
// 跨服协议
// ============================================================================

namespace ProtoType {
    enum Enum {
        SS2GS_CREATE_ROOM      = 1001,
        SS2GS_PLAYER_JOIN      = 1002,
        SS2GS_PLAYER_LEAVE     = 1003,
        SS2GS_FORCE_CLOSE_ROOM = 1004,

        GS2SS_ROOM_CREATED     = 2001,
        GS2SS_ROUND_RESULT     = 2002,
        GS2SS_ROOM_CLOSED      = 2003,
        GS2SS_PLAYER_DISCONNECT= 2004
    };
}

struct ProtoHeader {
    uint32  protoType;
    uint64  roomId;         // uint64 — 房间ID
    uint32  timestamp;
    uint32  dataLength;

    ProtoHeader()
        : protoType(0), roomId(0ULL), timestamp(0), dataLength(0)
    {}
};

struct SS2GS_CreateRoom {
    ProtoHeader header;
    uint32  gameMode;
    uint32  playerCount;

    struct PlayerEntry {
        uint64 userId;      // uint64 — 玩家ID
        uint32 rating;
        uint32 seatIdx;

        PlayerEntry() : userId(0ULL), rating(0), seatIdx(0) {}
    };

    PlayerEntry players[MahjongConfig::PLAYER_COUNT];

    SS2GS_CreateRoom()
        : gameMode(0), playerCount(0)
    {
        header.protoType = ProtoType::SS2GS_CREATE_ROOM;
    }
};

struct GS2SS_RoundResult {
    ProtoHeader header;
    uint32  roundIndex;
    uint64  winnerUserId;       // uint64 — 赢家ID（0 = 流局）
    bool    isZiMo;

    struct ScoreEntry {
        uint64 userId;          // uint64 — 玩家ID
        int32  scoreDelta;      // 积分变化（可为负）
        int32  cumulativeScore; // 累计积分（可为负）

        ScoreEntry() : userId(0ULL), scoreDelta(0), cumulativeScore(0) {}
    };
    uint32 scoreCount;
    ScoreEntry scores[MahjongConfig::PLAYER_COUNT];

    struct FanEntry {
        uint32 fanType;
        uint32 fanValue;

        FanEntry() : fanType(0), fanValue(0) {}
    };
    uint32 fanCount;
    FanEntry fans[FanType::FAN_TYPE_COUNT];

    GS2SS_RoundResult()
        : roundIndex(0), winnerUserId(0ULL), isZiMo(false)
        , scoreCount(0), fanCount(0)
    {
        header.protoType = ProtoType::GS2SS_ROUND_RESULT;
    }
};

struct GS2SS_RoomClosed {
    ProtoHeader header;
    uint32  totalRounds;
    uint32  reason;             // 0=正常, 1=全员断线, 2=超时

    GS2SS_RoomClosed()
        : totalRounds(0), reason(0)
    {
        header.protoType = ProtoType::GS2SS_ROOM_CLOSED;
    }
};

// ============================================================================
// 客户端协议
// ============================================================================
namespace ClientProtocol {

    namespace RequestType {
        enum Enum {
            DISCARD         = 1,
            DECLARE_ACTION  = 2,
            ZI_MO           = 3,
            AN_KONG         = 4,
            JIA_KONG        = 5,
            READY           = 6,
            CHAT            = 7
        };
    }

    struct ClientRequest {
        RequestType::Enum   type;
        uint64              userId;         // uint64 — 玩家ID
        uint32              tile;
        uint32              action;         // Action::Enum
        ChiOption           chiChoice;
        std::string         chatMessage;

        ClientRequest()
            : type(RequestType::DISCARD)
            , userId(0ULL), tile(0), action(0)
        {}
    };
}

// ============================================================================
// GameServerHandler — 请求处理器
// ============================================================================
class GameServerHandler {
public:
    GameServerHandler();
    ~GameServerHandler();

    void BindRoom(MahjongRoom* room);
    bool OnClientRequest(const ClientProtocol::ClientRequest& req);
    bool OnCreateRoom(const SS2GS_CreateRoom& msg);

private:
    MahjongRoom* room_;

    /// 通过 userId 查找座位号，未找到返回 INVALID_INDEX
    uint32 FindPlayerIdx(uint64 userId) const;

    GameServerHandler(const GameServerHandler&);
    GameServerHandler& operator=(const GameServerHandler&);
};

#endif // MAHJONG_H
