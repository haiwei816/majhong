// ============================================================================
// MahjongPlayer.h - 玩家状态结构体 & 得分结算
// ============================================================================
//
// 【职责】
//   1. MahjongPlayer - 单个玩家的完整运行时状态
//      - 身份信息（座位、座风、用户ID、人机标记）
//      - 牌面数据（手牌、副露、弃牌）
//      - 积分（当局 + 跨局累计）
//      - 连接/准备状态标记
//      - 手牌操作便捷方法（添加/移除/排序/升级杠）
//
//   2. ScoreSettlement - 一局结算时的分数变化记录
//      - 支持三种结算模式：放铳、自摸、流局
//      - 记录赢家/输家/番型详情
//
// 【设计原则】
//   - 纯数据结构（POD-like），业务逻辑在 MahjongRoom 中
//   - 手牌操作方法封装常用模式，减少 Room 层重复代码
//   - 单局/跨局数据分离，支持多局对战
//
// 【生命周期】
//   构造 → Reset() → [每局: ResetRound() → 游戏中 → 结算] → 析构
//
// C++98 严格模式, 允许使用 STL 容器
//
// ============================================================================

#ifndef MAHJONG_PLAYER_H
#define MAHJONG_PLAYER_H

#include "MahjongDefs.h"
#include "MahjongLogic.h"
#include <vector>

// ============================================================================
// MahjongPlayer - 玩家状态结构体
// ============================================================================
//
// 数据分类：
//   [身份信息] 跨场次不变（由 Init/SetPlayerInfo 设置）
//   [牌面数据] 每局重置（由 ResetRound 清空）
//   [积分]     score 每局重置, cumulativeScore 跨局累计
//   [状态标记] 网络/准备/响应标记
//
// ============================================================================
struct MahjongPlayer {

    // ========================================================================
    // 身份信息（跨场次不变）
    // ========================================================================
    int     playerIdx;          ///< 座位索引 (0-3)，固定分配
    int     wind;               ///< 座风: 1=东, 2=南, 3=西, 4=北
    bool    isHuman;            ///< 是否真人玩家（false = AI 托管）
    int     userId;             ///< 外部用户ID（SessionServer 分配的唯一标识）

    // ========================================================================
    // 牌面数据（每局重置）
    // ========================================================================
    std::vector<int>    hand;       ///< 手牌（牌编码数组，已排序）
    std::vector<Meld>   melds;      ///< 副露列表（吃/碰/明杠/暗杠/加杠）
    std::vector<int>    discards;   ///< 已打出的牌（按时间顺序）

    // ========================================================================
    // 积分
    // ========================================================================
    int     score;              ///< 当前局积分变化
    int     cumulativeScore;    ///< 累计积分（跨局，初始值 INITIAL_SCORE=500）

    // ========================================================================
    // 状态标记
    // ========================================================================
    bool    isReady;            ///< 是否已准备（开局前的准备状态）
    bool    isConnected;        ///< 是否在线（多人模式掉线检测）
    bool    hasDeclared;        ///< 本轮是否已提交吃碰杠胡响应

    // ========================================================================
    // 构造 & 重置
    // ========================================================================

    /// 构造函数：调用 Reset() 初始化所有字段
    MahjongPlayer()
    {
        Reset();
    }

    /// 完全重置：清空所有数据（用于玩家首次加入或重新分配座位）
    void Reset()
    {
        playerIdx = 0;
        wind = 0;
        isHuman = false;
        userId = 0;

        hand.clear();
        melds.clear();
        discards.clear();

        score = MahjongConfig::INITIAL_SCORE;
        cumulativeScore = MahjongConfig::INITIAL_SCORE;

        isReady = false;
        isConnected = false;
        hasDeclared = false;
    }

    /// 单局重置：清空牌面数据，保留身份信息和累计积分
    /// 在每局开始时调用（StartRound 中）
    void ResetRound()
    {
        hand.clear();
        melds.clear();
        discards.clear();

        score = 0;           // 当局积分从 0 开始
        hasDeclared = false;
    }

    // ========================================================================
    // 手牌操作
    // ========================================================================

    /// 添加一张牌到手牌（摸牌时调用）
    /// @param tileCode 牌编码
    /// 注意：添加后手牌未排序，需手动调用 SortHand()
    void AddTile(int tileCode)
    {
        hand.push_back(tileCode);
    }

    /// 从手牌移除一张指定牌（出牌/副露时调用）
    /// @param tileCode 要移除的牌编码
    /// @return 是否成功移除（false = 手牌中没有该牌）
    /// 委托给 TileWall::RemoveFromHand 实现
    bool RemoveTile(int tileCode)
    {
        return TileWall::RemoveFromHand(hand, tileCode);
    }

    /// 手牌排序（升序）
    /// 委托给 TileWall::SortHand 实现
    void SortHand()
    {
        TileWall::SortHand(hand);
    }

    /// 记录出牌（加入弃牌列表）
    /// @param tileCode 打出的牌编码
    /// 弃牌列表按时间顺序记录，用于牌河显示和 AI 分析
    void AddDiscard(int tileCode)
    {
        discards.push_back(tileCode);
    }

    /// 添加一组副露
    /// @param meld 副露数据（类型 + 牌组 + 来源玩家）
    void AddMeld(const Meld& meld)
    {
        melds.push_back(meld);
    }

    /// 将已有的碰升级为加杠
    /// @param tileCode 要加杠的牌编码
    /// @return 是否成功（false = 没找到对应的碰副露）
    ///
    /// 流程：
    ///   1. 在 melds 中查找 type=PONG 且 tiles[0]==tileCode 的副露
    ///   2. 将其 type 改为 JIA_KONG
    ///   3. 追加第 4 张牌到 tiles
    bool UpgradePongToKong(int tileCode)
    {
        for (size_t i = 0; i < melds.size(); ++i)
        {
            if (melds[i].type == MeldType::PONG
                && !melds[i].tiles.empty()
                && melds[i].tiles[0] == tileCode)
            {
                melds[i].type = MeldType::JIA_KONG;
                melds[i].tiles.push_back(tileCode);  // 3 张 → 4 张
                return true;
            }
        }
        return false;
    }
};

// ============================================================================
// ScoreSettlement - 得分结算记录
// ============================================================================
//
// 记录一局结束时每个玩家的分数变化。
//
// 三种结算模式：
//   1. 放铳（点炮）：放铳者一人扣分，赢家得分
//      CalcDiscardWin(winner, loser, totalScore)
//
//   2. 自摸：其余三家均摊扣分，赢家得分
//      CalcZiMoWin(winner, totalScore, playerCount)
//      注意：总分可能不被 3 整除，余数补给赢家确保 Σdeltas = 0
//
//   3. 流局：无分数变化
//      CalcDrawGame()
//
// ============================================================================
struct ScoreSettlement {
    int deltas[MahjongConfig::PLAYER_COUNT];    ///< 每个玩家的分数变化（正=得分, 负=扣分）
    int winnerIdx;                               ///< 赢家索引 (-1 = 流局)
    int loserIdx;                                ///< 放铳者索引 (-1 = 自摸或流局)
    bool isZiMo;                                 ///< 是否自摸胡牌
    FanResult fanResult;                         ///< 番型详情（赢家的番型列表和总分）

    /// 构造函数：初始化为无效状态
    ScoreSettlement()
        : winnerIdx(-1)
        , loserIdx(-1)
        , isZiMo(false)
    {
        for (int i = 0; i < MahjongConfig::PLAYER_COUNT; ++i)
            deltas[i] = 0;
    }

    /// 计算放铳（点炮）得分
    /// @param winner     赢家座位索引
    /// @param loser      放铳者座位索引
    /// @param totalScore 总得分（= BASE_SCORE × totalFan）
    /// 规则：loser 扣 totalScore，winner 得 totalScore，其他人不变
    void CalcDiscardWin(int winner, int loser, int totalScore)
    {
        winnerIdx = winner;
        loserIdx = loser;
        isZiMo = false;
        for (int i = 0; i < MahjongConfig::PLAYER_COUNT; ++i)
            deltas[i] = 0;
        deltas[winner] = totalScore;
        deltas[loser]  = -totalScore;
    }

    /// 计算自摸得分
    /// @param winner      赢家座位索引
    /// @param totalScore  总得分
    /// @param playerCount 玩家人数（通常为 4）
    ///
    /// 规则：
    ///   - 其余每人扣 totalScore / (playerCount - 1)
    ///   - 赢家得到的分数 = Σ(其他人扣的分)（确保总和为 0）
    ///   - 不整除时余数补给赢家（例：40 / 3 = 13*3=39，赢家多得 1）
    void CalcZiMoWin(int winner, int totalScore, int playerCount)
    {
        winnerIdx = winner;
        loserIdx = -1;       // 自摸无放铳者
        isZiMo = true;
        for (int i = 0; i < MahjongConfig::PLAYER_COUNT; ++i)
            deltas[i] = 0;

        // 每位输家的扣分（向下取整）
        int perPlayer = totalScore / (playerCount - 1);

        for (int i = 0; i < playerCount; ++i)
        {
            if (i != winner)
            {
                deltas[i] = -perPlayer;
            }
        }

        // 赢家得分 = 所有输家扣分之和的绝对值（确保 Σdeltas == 0）
        deltas[winner] = 0;
        for (int i = 0; i < playerCount; ++i)
        {
            if (i != winner) deltas[winner] -= deltas[i];
        }
    }

    /// 流局结算：无分数变化
    void CalcDrawGame()
    {
        winnerIdx = -1;
        loserIdx = -1;
        isZiMo = false;
        for (int i = 0; i < MahjongConfig::PLAYER_COUNT; ++i)
            deltas[i] = 0;
    }
};

#endif // MAHJONG_PLAYER_H
