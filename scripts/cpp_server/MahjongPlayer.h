// ============================================================================
// MahjongPlayer.h - 玩家状态结构体
// ============================================================================
// 纯数据结构, 无业务逻辑
// C++98 严格模式, 允许使用 STL 容器
// ============================================================================

#ifndef MAHJONG_PLAYER_H
#define MAHJONG_PLAYER_H

#include "MahjongDefs.h"
#include "MahjongLogic.h"
#include <vector>

// ============================================================================
// 玩家状态
// ============================================================================
struct MahjongPlayer {
    // --- 身份信息 ---
    int     playerIdx;          // 座位索引 (0-3)
    int     wind;               // 座风: 1=东, 2=南, 3=西, 4=北
    bool    isHuman;            // 是否真人玩家（vs AI）
    int     userId;             // 外部用户ID（SessionServer 分配）

    // --- 手牌 ---
    std::vector<int>    hand;       // 手牌

    // --- 副露 ---
    std::vector<Meld>   melds;      // 副露列表

    // --- 出牌记录 ---
    std::vector<int>    discards;   // 已打出的牌

    // --- 积分 ---
    int     score;              // 当前局积分
    int     cumulativeScore;    // 累计积分（跨局）

    // --- 状态标记 ---
    bool    isReady;            // 是否准备
    bool    isConnected;        // 是否在线（多人模式）
    bool    hasDeclared;        // 本轮是否已提交响应

    // ========================================================================
    // 方法
    // ========================================================================

    MahjongPlayer()
    {
        Reset();
    }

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

    // 重置一局的数据（保留累计分和身份信息）
    void ResetRound()
    {
        hand.clear();
        melds.clear();
        discards.clear();

        score = 0;
        hasDeclared = false;
    }

    // --- 手牌操作 ---

    // 添加一张牌到手牌
    void AddTile(int tileCode)
    {
        hand.push_back(tileCode);
    }

    // 从手牌移除一张牌
    bool RemoveTile(int tileCode)
    {
        return TileWall::RemoveFromHand(hand, tileCode);
    }

    // 排序手牌
    void SortHand()
    {
        TileWall::SortHand(hand);
    }

    // 添加出牌记录
    void AddDiscard(int tileCode)
    {
        discards.push_back(tileCode);
    }

    // 添加副露
    void AddMeld(const Meld& meld)
    {
        melds.push_back(meld);
    }

    // 将碰升级为加杠
    bool UpgradePongToKong(int tileCode)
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
// 得分变化记录（一局结算时使用）
// ============================================================================
struct ScoreSettlement {
    int deltas[MahjongConfig::PLAYER_COUNT];    // 每个玩家的分数变化
    int winnerIdx;                               // 赢家索引 (-1 表示流局)
    int loserIdx;                                // 放铳者索引 (-1 表示自摸/流局)
    bool isZiMo;                                 // 是否自摸
    FanResult fanResult;                         // 番型详情

    ScoreSettlement()
        : winnerIdx(-1)
        , loserIdx(-1)
        , isZiMo(false)
    {
        for (int i = 0; i < MahjongConfig::PLAYER_COUNT; ++i)
            deltas[i] = 0;
    }

    // 计算放铳得分: 放铳者一人扣, 赢家得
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

    // 计算自摸得分: 三家均扣, 赢家得
    void CalcZiMoWin(int winner, int totalScore, int playerCount)
    {
        winnerIdx = winner;
        loserIdx = -1;
        isZiMo = true;
        for (int i = 0; i < MahjongConfig::PLAYER_COUNT; ++i)
            deltas[i] = 0;

        int perPlayer = totalScore / (playerCount - 1);

        for (int i = 0; i < playerCount; ++i)
        {
            if (i != winner)
            {
                deltas[i] = -perPlayer;
            }
        }
        // 余数补给赢家（确保总和为 0）
        deltas[winner] = 0;
        for (int i = 0; i < playerCount; ++i)
        {
            if (i != winner) deltas[winner] -= deltas[i];
        }
    }

    // 流局: 无分数变化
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
