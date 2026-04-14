// ============================================================================
// MahjongLogic.cpp - 纯算法实现
// ============================================================================
// C++98 严格模式, 允许使用 STL 容器
// ============================================================================

#include "MahjongLogic.h"
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <algorithm>

// ============================================================================
// MahjongDefs 中声明的全局数据定义
// ============================================================================

const FanInfo FAN_TABLE[] = {
    /* PING_HU    */ FanInfo("\xe5\xb9\xb3\xe8\x83\xa1",       1),  // 平胡
    /* ZI_MO      */ FanInfo("\xe8\x87\xaa\xe6\x91\xb8",       1),  // 自摸
    /* PONG_PONG  */ FanInfo("\xe7\xa2\xb0\xe7\xa2\xb0\xe8\x83\xa1", 2),  // 碰碰胡
    /* QING_YI_SE */ FanInfo("\xe6\xb8\x85\xe4\xb8\x80\xe8\x89\xb2", 4),  // 清一色
    /* HUN_YI_SE  */ FanInfo("\xe6\xb7\xb7\xe4\xb8\x80\xe8\x89\xb2", 2),  // 混一色
    /* QI_DUI     */ FanInfo("\xe4\xb8\x83\xe5\xaf\xb9\xe5\xad\x90", 4),  // 七对子
    /* DA_SI_XI   */ FanInfo("\xe5\xa4\xa7\xe5\x9b\x9b\xe5\x96\x9c", 8),  // 大四喜
    /* XIAO_SI_XI */ FanInfo("\xe5\xb0\x8f\xe5\x9b\x9b\xe5\x96\x9c", 6),  // 小四喜
    /* ZI_YI_SE   */ FanInfo("\xe5\xad\x97\xe4\xb8\x80\xe8\x89\xb2", 8),  // 字一色
    /* QING_LONG  */ FanInfo("\xe4\xb8\x80\xe6\x9d\xa1\xe9\xbe\x99", 2)   // 一条龙
};

// ============================================================================
// TileWall 实现
// ============================================================================

std::vector<int> TileWall::Create()
{
    std::vector<int> tiles;
    tiles.reserve(MahjongConfig::TOTAL_TILES);

    // 万/条/筒 各 1-9, 每种4张
    for (int suit = 1; suit <= 3; ++suit)
    {
        for (int value = 1; value <= 9; ++value)
        {
            for (int k = 0; k < 4; ++k)
            {
                tiles.push_back(TileCode::Encode(suit, value));
            }
        }
    }
    // 风牌 东南西北, 每种4张
    for (int value = 1; value <= 4; ++value)
    {
        for (int k = 0; k < 4; ++k)
        {
            tiles.push_back(TileCode::Encode(MahjongSuit::FENG, value));
        }
    }
    // 箭牌 中发白, 每种4张
    for (int value = 1; value <= 3; ++value)
    {
        for (int k = 0; k < 4; ++k)
        {
            tiles.push_back(TileCode::Encode(MahjongSuit::JIAN, value));
        }
    }
    return tiles;
}

void TileWall::Shuffle(std::vector<int>& tiles)
{
    int count = (int)tiles.size();
    for (int i = count - 1; i >= 1; --i)
    {
        int j = rand() % (i + 1);
        std::swap(tiles[i], tiles[j]);
    }
}

int TileWall::Draw(std::vector<int>& wall)
{
    if (wall.empty()) return -1;
    int tile = wall.back();
    wall.pop_back();
    return tile;
}

void TileWall::SortHand(std::vector<int>& hand)
{
    std::sort(hand.begin(), hand.end());
}

bool TileWall::RemoveFromHand(std::vector<int>& hand, int tileCode)
{
    for (std::vector<int>::iterator it = hand.begin(); it != hand.end(); ++it)
    {
        if (*it == tileCode)
        {
            hand.erase(it);
            return true;
        }
    }
    return false;
}

std::map<int, int> TileWall::CountTiles(const std::vector<int>& hand)
{
    std::map<int, int> counts;
    for (size_t i = 0; i < hand.size(); ++i)
    {
        ++counts[hand[i]];
    }
    return counts;
}

// ============================================================================
// WinCheck 实现
// ============================================================================

bool WinCheck::CanWin(const std::vector<int>& hand)
{
    int handCount = (int)hand.size();
    if (handCount % 3 != 2) return false;

    std::map<int, int> counts = TileWall::CountTiles(hand);

    if (CheckStandardWin(counts)) return true;

    // counts 可能被 CheckStandardWin 修改后恢复了, 但为安全起见重建
    counts = TileWall::CountTiles(hand);
    return CheckSevenPairs(counts, handCount);
}

bool WinCheck::CheckStandardWin(std::map<int, int>& counts)
{
    std::vector<int> allKinds = TileCode::GetAllKinds();

    // 尝试每种牌作为对子
    for (size_t k = 0; k < allKinds.size(); ++k)
    {
        int code = allKinds[k];
        if (counts[code] >= 2)
        {
            counts[code] -= 2;
            bool ok = RemoveMelds(counts, allKinds, 0);
            counts[code] += 2;
            if (ok) return true;
        }
    }
    return false;
}

bool WinCheck::RemoveMelds(std::map<int, int>& counts,
                           const std::vector<int>& allKinds, int startIdx)
{
    // 找第一个数量>0的牌（从 startIdx 开始）
    int firstCode = -1;
    int foundIdx = -1;
    for (int k = startIdx; k < (int)allKinds.size(); ++k)
    {
        int code = allKinds[k];
        if (counts[code] > 0)
        {
            firstCode = code;
            foundIdx = k;
            break;
        }
    }

    // 全部移除完毕 = 成功
    if (firstCode < 0) return true;

    int suit = TileCode::GetSuit(firstCode);
    int value = TileCode::GetValue(firstCode);

    // 尝试刻子
    if (counts[firstCode] >= 3)
    {
        counts[firstCode] -= 3;
        if (RemoveMelds(counts, allKinds, foundIdx))
        {
            counts[firstCode] += 3;
            return true;
        }
        counts[firstCode] += 3;
    }

    // 尝试顺子（仅数牌, value <= 7）
    if (TileCode::IsNumberTile(firstCode) && value <= 7)
    {
        int c2 = TileCode::Encode(suit, value + 1);
        int c3 = TileCode::Encode(suit, value + 2);
        if (counts[c2] > 0 && counts[c3] > 0)
        {
            counts[firstCode] -= 1;
            counts[c2] -= 1;
            counts[c3] -= 1;
            if (RemoveMelds(counts, allKinds, foundIdx))
            {
                counts[firstCode] += 1;
                counts[c2] += 1;
                counts[c3] += 1;
                return true;
            }
            counts[firstCode] += 1;
            counts[c2] += 1;
            counts[c3] += 1;
        }
    }

    return false;
}

bool WinCheck::CheckSevenPairs(const std::map<int, int>& counts, int totalCount)
{
    if (totalCount != 14) return false;

    int pairCount = 0;
    for (std::map<int, int>::const_iterator it = counts.begin();
         it != counts.end(); ++it)
    {
        int cnt = it->second;
        if (cnt % 2 != 0) return false;
        pairCount += cnt / 2;
    }
    return pairCount == 7;
}

std::vector<int> WinCheck::GetListening(const std::vector<int>& hand)
{
    std::vector<int> result;
    std::vector<int> allKinds = TileCode::GetAllKinds();

    for (size_t k = 0; k < allKinds.size(); ++k)
    {
        int code = allKinds[k];
        // 构造测试手牌: 原手牌 + 这张牌
        std::vector<int> testHand(hand);
        testHand.push_back(code);

        if (CanWin(testHand))
        {
            result.push_back(code);
        }
    }
    return result;
}

// ============================================================================
// MeldCheck 实现
// ============================================================================

std::vector<ChiOption> MeldCheck::CanChi(const std::vector<int>& hand, int tile)
{
    std::vector<ChiOption> options;

    if (!TileCode::IsNumberTile(tile)) return options;

    int suit = TileCode::GetSuit(tile);
    int value = TileCode::GetValue(tile);

    std::map<int, int> counts = TileWall::CountTiles(hand);

    // tile 作左: 需要 tile+1, tile+2
    if (value <= 7)
    {
        int c2 = TileCode::Encode(suit, value + 1);
        int c3 = TileCode::Encode(suit, value + 2);
        if (counts[c2] > 0 && counts[c3] > 0)
        {
            options.push_back(ChiOption(tile, c2, c3));
        }
    }

    // tile 作中: 需要 tile-1, tile+1
    if (value >= 2 && value <= 8)
    {
        int c1 = TileCode::Encode(suit, value - 1);
        int c3 = TileCode::Encode(suit, value + 1);
        if (counts[c1] > 0 && counts[c3] > 0)
        {
            options.push_back(ChiOption(c1, tile, c3));
        }
    }

    // tile 作右: 需要 tile-2, tile-1
    if (value >= 3)
    {
        int c1 = TileCode::Encode(suit, value - 2);
        int c2 = TileCode::Encode(suit, value - 1);
        if (counts[c1] > 0 && counts[c2] > 0)
        {
            options.push_back(ChiOption(c1, c2, tile));
        }
    }

    return options;
}

bool MeldCheck::CanPong(const std::vector<int>& hand, int tile)
{
    int count = 0;
    for (size_t i = 0; i < hand.size(); ++i)
    {
        if (hand[i] == tile) ++count;
    }
    return count >= 2;
}

bool MeldCheck::CanMingKong(const std::vector<int>& hand, int tile)
{
    int count = 0;
    for (size_t i = 0; i < hand.size(); ++i)
    {
        if (hand[i] == tile) ++count;
    }
    return count >= 3;
}

std::vector<int> MeldCheck::CanAnKong(const std::vector<int>& hand)
{
    std::vector<int> result;
    std::map<int, int> counts = TileWall::CountTiles(hand);

    for (std::map<int, int>::const_iterator it = counts.begin();
         it != counts.end(); ++it)
    {
        if (it->second == 4)
        {
            result.push_back(it->first);
        }
    }
    return result;
}

std::vector<int> MeldCheck::CanJiaKong(const std::vector<int>& hand,
                                       const std::vector<Meld>& melds)
{
    std::vector<int> result;
    std::map<int, int> counts = TileWall::CountTiles(hand);

    for (size_t m = 0; m < melds.size(); ++m)
    {
        if (melds[m].type == MeldType::PONG && !melds[m].tiles.empty())
        {
            int code = melds[m].tiles[0];
            if (counts[code] > 0)
            {
                result.push_back(code);
            }
        }
    }
    return result;
}

// ============================================================================
// FanCalc 实现
// ============================================================================

FanResult FanCalc::CalcScore(const std::vector<int>& hand,
                             const std::vector<Meld>& melds,
                             int winTile, bool isZiMo)
{
    FanResult result;

    // 合并所有牌（手牌 + 副露）用于花色判定
    std::vector<int> allTiles(hand);
    for (size_t m = 0; m < melds.size(); ++m)
    {
        for (size_t t = 0; t < melds[m].tiles.size(); ++t)
        {
            allTiles.push_back(melds[m].tiles[t]);
        }
    }

    // 自摸
    if (isZiMo)
    {
        result.fans.push_back(FanType::ZI_MO);
    }

    // 碰碰胡
    if (IsPongPong(hand, melds))
    {
        result.fans.push_back(FanType::PONG_PONG);
    }

    // 清一色 / 混一色（互斥）
    if (IsQingYiSe(allTiles))
    {
        result.fans.push_back(FanType::QING_YI_SE);
    }
    else if (IsHunYiSe(allTiles))
    {
        result.fans.push_back(FanType::HUN_YI_SE);
    }

    // 七对子
    if (melds.empty())
    {
        std::map<int, int> counts = TileWall::CountTiles(hand);
        if (WinCheck::CheckSevenPairs(counts, (int)hand.size()))
        {
            result.fans.push_back(FanType::QI_DUI);
        }
    }

    // 字一色
    if (IsZiYiSe(allTiles))
    {
        result.fans.push_back(FanType::ZI_YI_SE);
    }

    // 大四喜 / 小四喜（互斥）
    if (IsDaSiXi(hand, melds))
    {
        result.fans.push_back(FanType::DA_SI_XI);
    }
    else if (IsXiaoSiXi(hand, melds))
    {
        result.fans.push_back(FanType::XIAO_SI_XI);
    }

    // 一条龙
    if (IsQingLong(hand, melds))
    {
        result.fans.push_back(FanType::QING_LONG);
    }

    // 平胡（兜底）
    if (result.fans.empty())
    {
        result.fans.push_back(FanType::PING_HU);
    }

    // 计算总分
    result.totalFan = 0;
    for (size_t i = 0; i < result.fans.size(); ++i)
    {
        result.totalFan += FAN_TABLE[result.fans[i]].value;
    }
    result.totalScore = MahjongConfig::BASE_SCORE * result.totalFan;

    return result;
}

bool FanCalc::IsPongPong(const std::vector<int>& hand,
                         const std::vector<Meld>& melds)
{
    // 副露必须全是碰或杠
    for (size_t m = 0; m < melds.size(); ++m)
    {
        if (melds[m].type == MeldType::CHI) return false;
    }

    // 手牌部分必须是对子+刻子
    std::map<int, int> counts = TileWall::CountTiles(hand);

    bool pairFound = false;
    for (std::map<int, int>::const_iterator it = counts.begin();
         it != counts.end(); ++it)
    {
        int cnt = it->second;
        if (cnt == 0) continue;
        if (cnt == 1) return false;
        if (cnt == 2)
        {
            if (pairFound) return false;
            pairFound = true;
        }
        // cnt == 3 是刻子, OK
        // cnt == 4 也视为合法（暗杠相关）
    }
    return true;
}

bool FanCalc::IsQingYiSe(const std::vector<int>& tiles)
{
    if (tiles.empty()) return false;
    int firstSuit = TileCode::GetSuit(tiles[0]);
    if (firstSuit > 3) return false;  // 必须是数牌花色
    for (size_t i = 1; i < tiles.size(); ++i)
    {
        if (TileCode::GetSuit(tiles[i]) != firstSuit) return false;
    }
    return true;
}

bool FanCalc::IsHunYiSe(const std::vector<int>& tiles)
{
    int numSuit = -1;
    bool hasHonor = false;
    for (size_t i = 0; i < tiles.size(); ++i)
    {
        int suit = TileCode::GetSuit(tiles[i]);
        if (suit <= 3)
        {
            if (numSuit < 0)
            {
                numSuit = suit;
            }
            else if (numSuit != suit)
            {
                return false;
            }
        }
        else
        {
            hasHonor = true;
        }
    }
    return numSuit >= 0 && hasHonor;  // 必须同时包含数牌和字牌
}

bool FanCalc::IsZiYiSe(const std::vector<int>& tiles)
{
    for (size_t i = 0; i < tiles.size(); ++i)
    {
        if (TileCode::IsNumberTile(tiles[i])) return false;
    }
    return !tiles.empty();
}

// ============================================================================
// 大四喜: 四种风牌各成刻子/杠
// ============================================================================

bool FanCalc::IsDaSiXi(const std::vector<int>& hand,
                        const std::vector<Meld>& melds)
{
    // 统计所有牌（手牌 + 副露）
    std::map<int, int> allCounts;
    for (size_t i = 0; i < hand.size(); ++i)
        ++allCounts[hand[i]];
    for (size_t m = 0; m < melds.size(); ++m)
        for (size_t t = 0; t < melds[m].tiles.size(); ++t)
            ++allCounts[melds[m].tiles[t]];

    // 四种风牌各需 >= 3 张
    for (int v = 1; v <= 4; ++v)
    {
        int code = TileCode::Encode(MahjongSuit::FENG, v);
        std::map<int, int>::const_iterator it = allCounts.find(code);
        int cnt = (it != allCounts.end()) ? it->second : 0;
        if (cnt < 3) return false;
    }
    return true;
}

// ============================================================================
// 小四喜: 三种风牌成刻 + 一种风牌成对
// ============================================================================

bool FanCalc::IsXiaoSiXi(const std::vector<int>& hand,
                          const std::vector<Meld>& melds)
{
    std::map<int, int> allCounts;
    for (size_t i = 0; i < hand.size(); ++i)
        ++allCounts[hand[i]];
    for (size_t m = 0; m < melds.size(); ++m)
        for (size_t t = 0; t < melds[m].tiles.size(); ++t)
            ++allCounts[melds[m].tiles[t]];

    int tripletCount = 0;
    int pairCount = 0;
    for (int v = 1; v <= 4; ++v)
    {
        int code = TileCode::Encode(MahjongSuit::FENG, v);
        std::map<int, int>::const_iterator it = allCounts.find(code);
        int cnt = (it != allCounts.end()) ? it->second : 0;
        if (cnt >= 3) ++tripletCount;
        else if (cnt == 2) ++pairCount;
    }
    return tripletCount == 3 && pairCount >= 1;
}

// ============================================================================
// 一条龙: 同一花色包含 1-9 各至少一张
// ============================================================================

bool FanCalc::IsQingLong(const std::vector<int>& hand,
                          const std::vector<Meld>& melds)
{
    std::map<int, int> allCounts;
    for (size_t i = 0; i < hand.size(); ++i)
        ++allCounts[hand[i]];
    for (size_t m = 0; m < melds.size(); ++m)
        for (size_t t = 0; t < melds[m].tiles.size(); ++t)
            ++allCounts[melds[m].tiles[t]];

    // 检查万/条/筒任一花色是否包含 1-9
    for (int suit = 1; suit <= 3; ++suit)
    {
        bool hasAll = true;
        for (int v = 1; v <= 9; ++v)
        {
            int code = TileCode::Encode(suit, v);
            std::map<int, int>::const_iterator it = allCounts.find(code);
            if (it == allCounts.end() || it->second < 1)
            {
                hasAll = false;
                break;
            }
        }
        if (hasAll) return true;
    }
    return false;
}
