// ============================================================================
// MahjongAI.cpp - AI 策略实现
// ============================================================================
// C++98 严格模式, 允许使用 STL 容器
// ============================================================================

#include "MahjongAI.h"
#include <cstdlib>

// 简易随机概率 (0.0 ~ 1.0)
static float RandFloat()
{
    return (float)(rand() % 1000) / 1000.0f;
}

// ============================================================================
// 出牌策略
// ============================================================================

int MahjongAI::ChooseDiscard(const std::vector<int>& hand,
                             const std::vector<Meld>& melds)
{
    if (hand.empty()) return -1;

    std::map<int, int> counts = TileWall::CountTiles(hand);

    // 计算每张牌的保留分, 选保留分最低的打出
    int bestIdx = 0;
    int bestScore = 999999;

    for (size_t i = 0; i < hand.size(); ++i)
    {
        int score = EvalTileKeepValue(hand[i], counts, hand, melds);
        if (score < bestScore)
        {
            bestScore = score;
            bestIdx = (int)i;
        }
    }

    return hand[bestIdx];
}

// ============================================================================
// 保留价值评估
// ============================================================================

int MahjongAI::EvalTileKeepValue(int code, const std::map<int, int>& counts,
                                  const std::vector<int>& hand,
                                  const std::vector<Meld>& melds)
{
    int suit = TileCode::GetSuit(code);
    int value = TileCode::GetValue(code);

    // 安全获取 count（map 的 const 版本不能用 [] 运算符）
    std::map<int, int>::const_iterator cntIt = counts.find(code);
    int cnt = (cntIt != counts.end()) ? cntIt->second : 0;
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
        int prev1Code = (value > 1) ? TileCode::Encode(suit, value - 1) : -1;
        int prev2Code = (value > 2) ? TileCode::Encode(suit, value - 2) : -1;
        int next1Code = (value < 9) ? TileCode::Encode(suit, value + 1) : -1;
        int next2Code = (value < 8) ? TileCode::Encode(suit, value + 2) : -1;

        std::map<int, int>::const_iterator it;

        int prev1 = 0;
        if (prev1Code >= 0) {
            it = counts.find(prev1Code);
            if (it != counts.end()) prev1 = it->second;
        }
        int prev2 = 0;
        if (prev2Code >= 0) {
            it = counts.find(prev2Code);
            if (it != counts.end()) prev2 = it->second;
        }
        int next1 = 0;
        if (next1Code >= 0) {
            it = counts.find(next1Code);
            if (it != counts.end()) next1 = it->second;
        }
        int next2 = 0;
        if (next2Code >= 0) {
            it = counts.find(next2Code);
            if (it != counts.end()) next2 = it->second;
        }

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
    std::vector<int> testHand(hand);
    TileWall::RemoveFromHand(testHand, code);

    std::vector<int> listenResult = WinCheck::GetListening(testHand);
    if (!listenResult.empty())
    {
        score -= 100;  // 打出后能听牌, 优先打出
    }

    return score;
}

// ============================================================================
// 吃碰杠胡响应策略
// ============================================================================

bool MahjongAI::DecideClaimAction(const std::vector<int>& hand,
                                   const std::vector<Meld>& melds,
                                   int tile,
                                   const std::vector<ActionInfo>& availableActions,
                                   Action::Enum& chosenAction,
                                   ChiOption& chosenChi)
{
    chosenAction = Action::PASS;
    chosenChi = ChiOption();

    if (availableActions.empty()) return false;

    // 优先级：胡 > 杠 > 碰 > 吃
    for (size_t a = 0; a < availableActions.size(); ++a)
    {
        if (availableActions[a].action == Action::WIN)
        {
            chosenAction = Action::WIN;
            return true;
        }
    }

    for (size_t a = 0; a < availableActions.size(); ++a)
    {
        if (availableActions[a].action == Action::KONG)
        {
            chosenAction = Action::KONG;
            return true;
        }
    }

    for (size_t a = 0; a < availableActions.size(); ++a)
    {
        if (availableActions[a].action == Action::PONG)
        {
            if (ShouldPong(hand, melds, tile))
            {
                chosenAction = Action::PONG;
                return true;
            }
        }
    }

    for (size_t a = 0; a < availableActions.size(); ++a)
    {
        if (availableActions[a].action == Action::CHI)
        {
            const ActionInfo& info = availableActions[a];
            ChiOption bestChi;
            if (ChooseBestChi(hand, melds, tile, info.chiOptions, bestChi))
            {
                chosenAction = Action::CHI;
                chosenChi = bestChi;
                return true;
            }
        }
    }

    return false;
}

// ============================================================================
// 是否值得碰
// ============================================================================

bool MahjongAI::ShouldPong(const std::vector<int>& hand,
                            const std::vector<Meld>& melds,
                            int tile)
{
    // 字牌一般值得碰
    if (TileCode::IsHonorTile(tile)) return true;

    // 已有副露, 接近胡牌
    if (!melds.empty()) return true;

    // 手牌少于10张
    if ((int)hand.size() <= 10) return true;

    // 默认70%概率碰
    return RandFloat() < 0.7f;
}

// ============================================================================
// 选择最佳吃法
// ============================================================================

bool MahjongAI::ChooseBestChi(const std::vector<int>& hand,
                               const std::vector<Meld>& melds,
                               int tile,
                               const std::vector<ChiOption>& chiOptions,
                               ChiOption& bestChi)
{
    if (chiOptions.empty()) return false;

    // 已有较多副露, 倾向吃
    if (melds.size() >= 2)
    {
        bestChi = chiOptions[0];
        return true;
    }

    // 手牌较少时倾向吃
    if ((int)hand.size() <= 7)
    {
        bestChi = chiOptions[0];
        return true;
    }

    // 40%概率吃
    if (RandFloat() < 0.4f)
    {
        bestChi = chiOptions[0];
        return true;
    }

    return false;
}

// ============================================================================
// 摸牌后决策
// ============================================================================

Action::Enum MahjongAI::DecideDrawAction(const std::vector<int>& hand,
                                          const std::vector<Meld>& melds,
                                          const std::vector<ActionInfo>& availableActions,
                                          int& outTile)
{
    outTile = 0;
    if (availableActions.empty()) return Action::PASS;

    // 自摸优先
    for (size_t a = 0; a < availableActions.size(); ++a)
    {
        if (availableActions[a].action == Action::WIN)
        {
            return Action::WIN;
        }
    }

    // 暗杠一般都杠
    for (size_t a = 0; a < availableActions.size(); ++a)
    {
        if (availableActions[a].action == Action::AN_KONG)
        {
            outTile = availableActions[a].tile;
            return Action::AN_KONG;
        }
    }

    // 加杠 80% 概率
    for (size_t a = 0; a < availableActions.size(); ++a)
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
