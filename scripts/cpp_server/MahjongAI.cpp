// ============================================================================
// MahjongAI.cpp - AI 策略实现
// ============================================================================
// C++98 严格模式
// ============================================================================

#include "MahjongAI.h"
#include <cstdlib>
#include <cstring>

// 简易随机概率 (0.0 ~ 1.0)
static float RandFloat()
{
    return (float)(rand() % 1000) / 1000.0f;
}

// ============================================================================
// 出牌策略
// ============================================================================

int MahjongAI::ChooseDiscard(const int hand[], int handCount,
                             const Meld melds[], int meldCount)
{
    if (handCount <= 0) return -1;

    int counts[TILE_COUNT_TABLE_SIZE];
    TileWall::CountTiles(hand, handCount, counts);

    // 计算每张牌的保留分, 选保留分最低的打出
    int bestIdx = 0;
    int bestScore = 999999;

    for (int i = 0; i < handCount; ++i)
    {
        int score = EvalTileKeepValue(hand[i], counts, hand, handCount, melds, meldCount);
        if (score < bestScore)
        {
            bestScore = score;
            bestIdx = i;
        }
    }

    return hand[bestIdx];
}

// ============================================================================
// 保留价值评估
// ============================================================================

int MahjongAI::EvalTileKeepValue(int code, const int counts[],
                                  const int hand[], int handCount,
                                  const Meld melds[], int meldCount)
{
    int suit = TileCode::GetSuit(code);
    int value = TileCode::GetValue(code);
    int cnt = counts[code];
    int score = 0;

    // 对子/刻子价值高
    if (cnt >= 3) score += 40;
    else if (cnt == 2) score += 20;

    // 数牌中间值更有用
    if (TileCode::IsNumberTile(code))
    {
        if (value == 1 || value == 9)
            score += 1;
        else if (value == 2 || value == 8)
            score += 3;
        else
            score += 5;

        // 相邻牌（搭子）
        int prev1 = (value > 1) ? counts[TileCode::Encode(suit, value - 1)] : 0;
        int prev2 = (value > 2) ? counts[TileCode::Encode(suit, value - 2)] : 0;
        int next1 = (value < 9) ? counts[TileCode::Encode(suit, value + 1)] : 0;
        int next2 = (value < 8) ? counts[TileCode::Encode(suit, value + 2)] : 0;

        // 连张
        if (prev1 > 0) score += 8;
        if (next1 > 0) score += 8;
        // 间张
        if (prev2 > 0 && prev1 == 0) score += 4;
        if (next2 > 0 && next1 == 0) score += 4;
    }
    else
    {
        // 字牌单张价值低
        if (cnt == 1) score += 0;
    }

    // 打出后检查听牌
    int testHand[MahjongConfig::MAX_HAND + 4];
    int testCount = 0;
    TileWall::CopyHand(hand, handCount, testHand, testCount);
    TileWall::RemoveFromHand(testHand, testCount, code);

    int listenResult[TileCode::ALL_TILE_KINDS_COUNT];
    int listenCount = WinCheck::GetListening(testHand, testCount, listenResult, TileCode::ALL_TILE_KINDS_COUNT);
    if (listenCount > 0)
    {
        score -= 100;  // 打出后能听牌, 优先打出
    }

    return score;
}

// ============================================================================
// 吃碰杠胡响应策略
// ============================================================================

bool MahjongAI::DecideClaimAction(const int hand[], int handCount,
                                   const Meld melds[], int meldCount,
                                   int tile,
                                   const ActionInfo availableActions[], int actionCount,
                                   Action::Enum& chosenAction,
                                   int chosenChiTiles[3])
{
    chosenAction = Action::PASS;
    memset(chosenChiTiles, 0, sizeof(int) * 3);

    if (actionCount == 0) return false;

    // 优先级：胡 > 杠 > 碰 > 吃
    for (int a = 0; a < actionCount; ++a)
    {
        if (availableActions[a].action == Action::WIN)
        {
            chosenAction = Action::WIN;
            return true;
        }
    }

    for (int a = 0; a < actionCount; ++a)
    {
        if (availableActions[a].action == Action::KONG)
        {
            chosenAction = Action::KONG;
            return true;
        }
    }

    for (int a = 0; a < actionCount; ++a)
    {
        if (availableActions[a].action == Action::PONG)
        {
            if (ShouldPong(hand, handCount, melds, meldCount, tile))
            {
                chosenAction = Action::PONG;
                return true;
            }
        }
    }

    for (int a = 0; a < actionCount; ++a)
    {
        if (availableActions[a].action == Action::CHI)
        {
            const ActionInfo& info = availableActions[a];
            int bestChi[3];
            if (ChooseBestChi(hand, handCount, melds, meldCount, tile,
                              info.chiOptions, info.chiOptionCount, bestChi))
            {
                chosenAction = Action::CHI;
                memcpy(chosenChiTiles, bestChi, sizeof(int) * 3);
                return true;
            }
        }
    }

    return false;
}

// ============================================================================
// 是否值得碰
// ============================================================================

bool MahjongAI::ShouldPong(const int hand[], int handCount,
                            const Meld melds[], int meldCount,
                            int tile)
{
    // 字牌一般值得碰
    if (TileCode::IsHonorTile(tile)) return true;

    // 已有副露, 接近胡牌
    if (meldCount >= 1) return true;

    // 手牌少于10张
    if (handCount <= 10) return true;

    // 默认70%概率碰
    return RandFloat() < 0.7f;
}

// ============================================================================
// 选择最佳吃法
// ============================================================================

bool MahjongAI::ChooseBestChi(const int hand[], int handCount,
                               const Meld melds[], int meldCount,
                               int tile,
                               const int chiOptions[][3], int optionCount,
                               int bestChi[3])
{
    if (optionCount <= 0) return false;

    // 已有较多副露, 倾向吃
    if (meldCount >= 2)
    {
        memcpy(bestChi, chiOptions[0], sizeof(int) * 3);
        return true;
    }

    // 手牌较少时倾向吃
    if (handCount <= 7)
    {
        memcpy(bestChi, chiOptions[0], sizeof(int) * 3);
        return true;
    }

    // 40%概率吃
    if (RandFloat() < 0.4f)
    {
        memcpy(bestChi, chiOptions[0], sizeof(int) * 3);
        return true;
    }

    return false;
}

// ============================================================================
// 摸牌后决策
// ============================================================================

Action::Enum MahjongAI::DecideDrawAction(const int hand[], int handCount,
                                          const Meld melds[], int meldCount,
                                          const ActionInfo availableActions[], int actionCount,
                                          int& outTile)
{
    outTile = 0;
    if (actionCount == 0) return Action::PASS;

    // 自摸优先
    for (int a = 0; a < actionCount; ++a)
    {
        if (availableActions[a].action == Action::WIN)
        {
            return Action::WIN;
        }
    }

    // 暗杠一般都杠
    for (int a = 0; a < actionCount; ++a)
    {
        if (availableActions[a].action == Action::AN_KONG)
        {
            outTile = availableActions[a].tile;
            return Action::AN_KONG;
        }
    }

    // 加杠 80% 概率
    for (int a = 0; a < actionCount; ++a)
    {
        if (availableActions[a].action == Action::JIA_KONG)
        {
            if (RandFloat() < 0.8f)
            {
                outTile = availableActions[a].tile;
                return Action::JIA_KONG;
            }
        }
    }

    return Action::PASS;
}
