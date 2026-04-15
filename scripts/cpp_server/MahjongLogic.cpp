// ============================================================================
// MahjongLogic.cpp - 麻将核心算法实现
// ============================================================================
//
// 本文件实现 MahjongLogic.h 中声明的全部算法函数。
// 分为四个部分：
//   1. FAN_TABLE 全局数据定义
//   2. TileWall  牌墙操作
//   3. WinCheck  胡牌检测（回溯法）
//   4. MeldCheck 吃碰杠判断
//   5. FanCalc   番型计算
//
// C++98 严格模式, 允许使用 STL 容器
//
// ============================================================================

#include "MahjongLogic.h"
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <algorithm>

// ============================================================================
// 全局番型数据表定义（声明在 MahjongDefs.h）
// ============================================================================
// 索引对应 FanType::Enum，按枚举顺序排列
// 每项包含：番型名称（UTF-8 编码）、番值
// 注意：名称使用 UTF-8 转义序列，确保跨平台编译兼容

const FanInfo FAN_TABLE[] = {
    /* PING_HU    (0) */ FanInfo("\xe5\xb9\xb3\xe8\x83\xa1",       1),  // 平胡     - 兜底番
    /* ZI_MO      (1) */ FanInfo("\xe8\x87\xaa\xe6\x91\xb8",       1),  // 自摸     - 自己摸到胡牌
    /* PONG_PONG  (2) */ FanInfo("\xe7\xa2\xb0\xe7\xa2\xb0\xe8\x83\xa1", 2),  // 碰碰胡   - 全刻子
    /* QING_YI_SE (3) */ FanInfo("\xe6\xb8\x85\xe4\xb8\x80\xe8\x89\xb2", 4),  // 清一色   - 单一数牌花色
    /* HUN_YI_SE  (4) */ FanInfo("\xe6\xb7\xb7\xe4\xb8\x80\xe8\x89\xb2", 2),  // 混一色   - 数牌+字牌
    /* QI_DUI     (5) */ FanInfo("\xe4\xb8\x83\xe5\xaf\xb9\xe5\xad\x90", 4),  // 七对子   - 7个对子
    /* DA_SI_XI   (6) */ FanInfo("\xe5\xa4\xa7\xe5\x9b\x9b\xe5\x96\x9c", 8),  // 大四喜   - 四风各成刻
    /* XIAO_SI_XI (7) */ FanInfo("\xe5\xb0\x8f\xe5\x9b\x9b\xe5\x96\x9c", 6),  // 小四喜   - 三风刻+一风对
    /* ZI_YI_SE   (8) */ FanInfo("\xe5\xad\x97\xe4\xb8\x80\xe8\x89\xb2", 8),  // 字一色   - 全字牌
    /* QING_LONG  (9) */ FanInfo("\xe4\xb8\x80\xe6\x9d\xa1\xe9\xbe\x99", 2)   // 一条龙   - 同花色1-9
};

// ############################################################################
//
//  第一部分：TileWall - 牌墙操作
//
// ############################################################################

// ----------------------------------------------------------------------------
// Create: 生成一副完整的 136 张麻将牌
// ----------------------------------------------------------------------------
// 牌的构成：
//   数牌：万(suit=1) × 9种 × 4张 = 36 张
//         条(suit=2) × 9种 × 4张 = 36 张
//         筒(suit=3) × 9种 × 4张 = 36 张
//   字牌：风(suit=4) × 4种 × 4张 = 16 张  (东南西北)
//         箭(suit=5) × 3种 × 4张 = 12 张  (中发白)
//   合计：36 + 36 + 36 + 16 + 12 = 136 张
// ----------------------------------------------------------------------------
std::vector<int> TileWall::Create()
{
    std::vector<int> tiles;
    tiles.reserve(MahjongConfig::TOTAL_TILES);  // 预分配 136

    // 数牌：万(1)/条(2)/筒(3)，每种花色 1-9，每个值 4 张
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

    // 风牌：东(1)/南(2)/西(3)/北(4)，每种 4 张
    for (int value = 1; value <= 4; ++value)
    {
        for (int k = 0; k < 4; ++k)
        {
            tiles.push_back(TileCode::Encode(MahjongSuit::FENG, value));
        }
    }

    // 箭牌：中(1)/发(2)/白(3)，每种 4 张
    for (int value = 1; value <= 3; ++value)
    {
        for (int k = 0; k < 4; ++k)
        {
            tiles.push_back(TileCode::Encode(MahjongSuit::JIAN, value));
        }
    }

    return tiles;
}

// ----------------------------------------------------------------------------
// Shuffle: Fisher-Yates 洗牌算法
// ----------------------------------------------------------------------------
// 从尾部开始，每次与前方随机位置交换
// 时间复杂度 O(n)，空间复杂度 O(1)
// 注意：依赖 rand()，调用方需先 srand() 设置种子
// ----------------------------------------------------------------------------
void TileWall::Shuffle(std::vector<int>& tiles)
{
    int count = (int)tiles.size();
    for (int i = count - 1; i >= 1; --i)
    {
        int j = rand() % (i + 1);  // 随机选择 [0, i] 范围内的位置
        std::swap(tiles[i], tiles[j]);
    }
}

// ----------------------------------------------------------------------------
// Draw: 从牌墙尾部摸一张牌
// ----------------------------------------------------------------------------
// 选择从尾部取牌（pop_back）而非头部（erase(begin)），
// 因为 vector::pop_back() 是 O(1)，而 erase(begin) 是 O(n)
// ----------------------------------------------------------------------------
int TileWall::Draw(std::vector<int>& wall)
{
    if (wall.empty()) return -1;  // 牌墙已空，无牌可摸
    int tile = wall.back();
    wall.pop_back();
    return tile;
}

// ----------------------------------------------------------------------------
// SortHand: 手牌升序排序
// ----------------------------------------------------------------------------
// 排序后效果：同花色的牌相邻，花色内按值排列
// 例：101,102,103... 201,202... 401,402...
// 便于顺子检测算法和客户端 UI 显示
// ----------------------------------------------------------------------------
void TileWall::SortHand(std::vector<int>& hand)
{
    std::sort(hand.begin(), hand.end());
}

// ----------------------------------------------------------------------------
// RemoveFromHand: 从手牌移除一张指定牌
// ----------------------------------------------------------------------------
// 线性查找第一个匹配项并 erase
// 注意：只移除一张，手牌中可能有多张同编码牌
// 返回 false 表示手牌中没有该牌（非法操作）
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// CountTiles: 统计每种牌的数量
// ----------------------------------------------------------------------------
// 返回 map<牌编码, 数量>，用于胡牌检测、番型判断等
// 例：{101,101,102,301} → {101:2, 102:1, 301:1}
// ----------------------------------------------------------------------------
std::map<int, int> TileWall::CountTiles(const std::vector<int>& hand)
{
    std::map<int, int> counts;
    for (size_t i = 0; i < hand.size(); ++i)
    {
        ++counts[hand[i]];
    }
    return counts;
}

// ############################################################################
//
//  第二部分：WinCheck - 胡牌检测
//
// ############################################################################

// ----------------------------------------------------------------------------
// CanWin: 胡牌检测主入口
// ----------------------------------------------------------------------------
// 先验条件：手牌张数必须满足 3n+2（如 2,5,8,11,14 张）
// 检测顺序：标准型优先 → 七对子
// ----------------------------------------------------------------------------
bool WinCheck::CanWin(const std::vector<int>& hand)
{
    int handCount = (int)hand.size();

    // 手牌数必须是 3n+2（n个面子 + 1个雀头）
    if (handCount % 3 != 2) return false;

    std::map<int, int> counts = TileWall::CountTiles(hand);

    // 尝试标准型：N面子 + 1雀头
    if (CheckStandardWin(counts)) return true;

    // counts 可能被 CheckStandardWin 内部修改后回溯恢复了
    // 为安全起见重建（避免回溯不完整的极端情况）
    counts = TileWall::CountTiles(hand);

    // 尝试七对子
    return CheckSevenPairs(counts, handCount);
}

// ----------------------------------------------------------------------------
// CheckStandardWin: 标准型胡牌检测
// ----------------------------------------------------------------------------
// 算法：
//   遍历所有 34 种牌 → 尝试每种作为雀头（减 2）
//   → 调用 RemoveMelds 尝试将剩余牌组成面子
//   → 全部组成功 = 胡牌
// 注意：counts 会被临时修改，但每次尝试后恢复
// ----------------------------------------------------------------------------
bool WinCheck::CheckStandardWin(std::map<int, int>& counts)
{
    // 获取所有 34 种牌编码（用于有序遍历）
    std::vector<int> allKinds = TileCode::GetAllKinds();

    // 遍历每种牌，尝试作为雀头（对子）
    for (size_t k = 0; k < allKinds.size(); ++k)
    {
        int code = allKinds[k];
        if (counts[code] >= 2)
        {
            counts[code] -= 2;                   // 减去雀头
            bool ok = RemoveMelds(counts, allKinds, 0);  // 递归移除面子
            counts[code] += 2;                   // 回溯恢复
            if (ok) return true;
        }
    }
    return false;
}

// ----------------------------------------------------------------------------
// RemoveMelds: 递归移除面子（回溯法核心）
// ----------------------------------------------------------------------------
// 算法思路：
//   1. 从 startIdx 开始找第一张数量 > 0 的牌
//   2. 没有了 → 全部移除完毕，返回 true（胡牌成功）
//   3. 尝试刻子：该牌 >= 3 张 → 减 3 → 递归 → 回溯
//   4. 尝试顺子：该牌是数牌且 value <= 7 → 检查连续 3 张 → 各减 1 → 递归 → 回溯
//   5. 都不行 → 返回 false
//
// 为什么从 startIdx 开始而不是从头开始？
//   避免重复搜索已经处理过的位置，剪枝优化
// ----------------------------------------------------------------------------
bool WinCheck::RemoveMelds(std::map<int, int>& counts,
                           const std::vector<int>& allKinds, int startIdx)
{
    // 找第一个数量 > 0 的牌（从 startIdx 开始）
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

    // 全部移除完毕 = 胡牌成功
    if (firstCode < 0) return true;

    int suit = TileCode::GetSuit(firstCode);
    int value = TileCode::GetValue(firstCode);

    // --- 尝试刻子（3 张相同） ---
    if (counts[firstCode] >= 3)
    {
        counts[firstCode] -= 3;
        if (RemoveMelds(counts, allKinds, foundIdx))
        {
            counts[firstCode] += 3;  // 回溯恢复
            return true;
        }
        counts[firstCode] += 3;      // 回溯恢复
    }

    // --- 尝试顺子（3 张连续，仅数牌，value <= 7 才能组成顺子） ---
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
            counts[firstCode] += 1;  // 回溯恢复
            counts[c2] += 1;
            counts[c3] += 1;
        }
    }

    return false;  // 无法组成面子
}

// ----------------------------------------------------------------------------
// CheckSevenPairs: 七对子检测
// ----------------------------------------------------------------------------
// 规则：
//   - 手牌总数必须为 14 张
//   - 每种牌的数量必须是偶数（0、2 或 4）
//   - 对子总数恰好为 7
// 注意：4 张相同牌算 2 个对子（"豪华七对"在某些规则中额外加番）
// ----------------------------------------------------------------------------
bool WinCheck::CheckSevenPairs(const std::map<int, int>& counts, int totalCount)
{
    if (totalCount != 14) return false;

    int pairCount = 0;
    for (std::map<int, int>::const_iterator it = counts.begin();
         it != counts.end(); ++it)
    {
        int cnt = it->second;
        if (cnt % 2 != 0) return false;  // 有奇数张的牌 → 不是七对
        pairCount += cnt / 2;
    }
    return pairCount == 7;
}

// ----------------------------------------------------------------------------
// GetListening: 获取听牌列表
// ----------------------------------------------------------------------------
// 暴力枚举所有 34 种牌，逐一加入手牌测试能否胡牌
// 时间复杂度：O(34 × CanWin复杂度)
// 实际性能：< 1ms，满足实时需求
// 输入：3n+1 张手牌（如 13 张，等待摸牌状态）
// ----------------------------------------------------------------------------
std::vector<int> WinCheck::GetListening(const std::vector<int>& hand)
{
    std::vector<int> result;
    std::vector<int> allKinds = TileCode::GetAllKinds();

    for (size_t k = 0; k < allKinds.size(); ++k)
    {
        int code = allKinds[k];
        // 构造测试手牌：原手牌 + 候选牌
        std::vector<int> testHand(hand);
        testHand.push_back(code);

        if (CanWin(testHand))
        {
            result.push_back(code);
        }
    }
    return result;
}

// ############################################################################
//
//  第三部分：MeldCheck - 吃碰杠判断
//
// ############################################################################

// ----------------------------------------------------------------------------
// CanChi: 判断能否吃，返回所有合法吃牌组合
// ----------------------------------------------------------------------------
// 吃的三种情况（tile 在顺子中的位置）：
//   1. tile 作左端：需要手中有 tile+1 和 tile+2
//   2. tile 作中间：需要手中有 tile-1 和 tile+1
//   3. tile 作右端：需要手中有 tile-2 和 tile-1
//
// 约束条件：
//   - 仅数牌（suit 1-3）可吃，字牌（风/箭）不可吃
//   - 仅下家可吃（上家打出的牌），此约束由 MahjongRoom 层校验
//   - value 范围限制保证不越界（如 value=8 不能作左端）
// ----------------------------------------------------------------------------
std::vector<ChiOption> MeldCheck::CanChi(const std::vector<int>& hand, int tile)
{
    std::vector<ChiOption> options;

    // 字牌不可吃
    if (!TileCode::IsNumberTile(tile)) return options;

    int suit = TileCode::GetSuit(tile);
    int value = TileCode::GetValue(tile);

    std::map<int, int> counts = TileWall::CountTiles(hand);

    // 情况 1: tile 作左端 → 需要 tile+1, tile+2（value <= 7）
    if (value <= 7)
    {
        int c2 = TileCode::Encode(suit, value + 1);
        int c3 = TileCode::Encode(suit, value + 2);
        if (counts[c2] > 0 && counts[c3] > 0)
        {
            options.push_back(ChiOption(tile, c2, c3));
        }
    }

    // 情况 2: tile 作中间 → 需要 tile-1, tile+1（2 <= value <= 8）
    if (value >= 2 && value <= 8)
    {
        int c1 = TileCode::Encode(suit, value - 1);
        int c3 = TileCode::Encode(suit, value + 1);
        if (counts[c1] > 0 && counts[c3] > 0)
        {
            options.push_back(ChiOption(c1, tile, c3));
        }
    }

    // 情况 3: tile 作右端 → 需要 tile-2, tile-1（value >= 3）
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

// ----------------------------------------------------------------------------
// CanPong: 判断能否碰（手中有 >= 2 张同牌）
// ----------------------------------------------------------------------------
bool MeldCheck::CanPong(const std::vector<int>& hand, int tile)
{
    int count = 0;
    for (size_t i = 0; i < hand.size(); ++i)
    {
        if (hand[i] == tile) ++count;
    }
    return count >= 2;
}

// ----------------------------------------------------------------------------
// CanMingKong: 判断能否明杠（手中有 >= 3 张 + 他人打出 1 张 = 4 张）
// ----------------------------------------------------------------------------
bool MeldCheck::CanMingKong(const std::vector<int>& hand, int tile)
{
    int count = 0;
    for (size_t i = 0; i < hand.size(); ++i)
    {
        if (hand[i] == tile) ++count;
    }
    return count >= 3;
}

// ----------------------------------------------------------------------------
// CanAnKong: 判断能否暗杠（手中有 4 张同牌）
// ----------------------------------------------------------------------------
// 返回可暗杠的所有牌编码（一手牌可能有多种暗杠选择）
// 例：手牌有 4 张一万和 4 张东风 → 返回 {101, 401}
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// CanJiaKong: 判断能否加杠
// ----------------------------------------------------------------------------
// 条件：已有碰的副露 + 手牌中还有一张同牌
// 即碰了 3 张后又摸到第 4 张，升级为杠
// 返回：可加杠的所有牌编码列表
// ----------------------------------------------------------------------------
std::vector<int> MeldCheck::CanJiaKong(const std::vector<int>& hand,
                                       const std::vector<Meld>& melds)
{
    std::vector<int> result;
    std::map<int, int> counts = TileWall::CountTiles(hand);

    // 遍历已有副露，找到碰的副露
    for (size_t m = 0; m < melds.size(); ++m)
    {
        if (melds[m].type == MeldType::PONG && !melds[m].tiles.empty())
        {
            int code = melds[m].tiles[0];
            // 手牌中还有一张同牌 → 可加杠
            if (counts[code] > 0)
            {
                result.push_back(code);
            }
        }
    }
    return result;
}

// ############################################################################
//
//  第四部分：FanCalc - 番型计算
//
// ############################################################################

// ----------------------------------------------------------------------------
// CalcScore: 番型检测主入口
// ----------------------------------------------------------------------------
// 检测流程（按优先级/互斥关系排列）：
//   1. 自摸（独立，可叠加）
//   2. 碰碰胡（独立，可叠加）
//   3. 清一色 / 混一色（互斥，清一色优先）
//   4. 七对子（独立，需无副露且手牌 14 张）
//   5. 字一色（独立）
//   6. 大四喜 / 小四喜（互斥，大四喜优先）
//   7. 一条龙（独立）
//   8. 平胡（兜底，仅当无其他番型时生效）
//
// 计分公式：totalScore = BASE_SCORE × Σ(各番型番值)
// ----------------------------------------------------------------------------
FanResult FanCalc::CalcScore(const std::vector<int>& hand,
                             const std::vector<Meld>& melds,
                             int winTile, bool isZiMo)
{
    FanResult result;

    // 合并所有牌（手牌 + 副露中的牌）用于花色统一判定
    std::vector<int> allTiles(hand);
    for (size_t m = 0; m < melds.size(); ++m)
    {
        for (size_t t = 0; t < melds[m].tiles.size(); ++t)
        {
            allTiles.push_back(melds[m].tiles[t]);
        }
    }

    // --- 自摸 (1番，可叠加) ---
    if (isZiMo)
    {
        result.fans.push_back(FanType::ZI_MO);
    }

    // --- 碰碰胡 (2番，全刻子无顺子) ---
    if (IsPongPong(hand, melds))
    {
        result.fans.push_back(FanType::PONG_PONG);
    }

    // --- 清一色 (4番) / 混一色 (2番) - 互斥，清一色优先 ---
    if (IsQingYiSe(allTiles))
    {
        result.fans.push_back(FanType::QING_YI_SE);
    }
    else if (IsHunYiSe(allTiles))
    {
        result.fans.push_back(FanType::HUN_YI_SE);
    }

    // --- 七对子 (4番) - 需无副露 ---
    if (melds.empty())
    {
        std::map<int, int> counts = TileWall::CountTiles(hand);
        if (WinCheck::CheckSevenPairs(counts, (int)hand.size()))
        {
            result.fans.push_back(FanType::QI_DUI);
        }
    }

    // --- 字一色 (8番) ---
    if (IsZiYiSe(allTiles))
    {
        result.fans.push_back(FanType::ZI_YI_SE);
    }

    // --- 大四喜 (8番) / 小四喜 (6番) - 互斥，大四喜优先 ---
    if (IsDaSiXi(hand, melds))
    {
        result.fans.push_back(FanType::DA_SI_XI);
    }
    else if (IsXiaoSiXi(hand, melds))
    {
        result.fans.push_back(FanType::XIAO_SI_XI);
    }

    // --- 一条龙 (2番) ---
    if (IsQingLong(hand, melds))
    {
        result.fans.push_back(FanType::QING_LONG);
    }

    // --- 平胡 (1番，兜底) - 没有任何其他番型时生效 ---
    if (result.fans.empty())
    {
        result.fans.push_back(FanType::PING_HU);
    }

    // --- 计算总番数和总分 ---
    result.totalFan = 0;
    for (size_t i = 0; i < result.fans.size(); ++i)
    {
        result.totalFan += FAN_TABLE[result.fans[i]].value;
    }
    result.totalScore = MahjongConfig::BASE_SCORE * result.totalFan;

    return result;
}

// ----------------------------------------------------------------------------
// IsPongPong: 碰碰胡检测
// ----------------------------------------------------------------------------
// 条件：
//   1. 副露中不含吃（全是碰/杠）
//   2. 手牌中每种牌的数量为 2（雀头）或 3（刻子）或 4（未开杠的暗刻）
//   3. 雀头只能有一个
// ----------------------------------------------------------------------------
bool FanCalc::IsPongPong(const std::vector<int>& hand,
                         const std::vector<Meld>& melds)
{
    // 副露必须全是碰或杠（不能有吃/顺子）
    for (size_t m = 0; m < melds.size(); ++m)
    {
        if (melds[m].type == MeldType::CHI) return false;
    }

    // 手牌部分必须全是刻子 + 最多一个对子（雀头）
    std::map<int, int> counts = TileWall::CountTiles(hand);

    bool pairFound = false;
    for (std::map<int, int>::const_iterator it = counts.begin();
         it != counts.end(); ++it)
    {
        int cnt = it->second;
        if (cnt == 0) continue;
        if (cnt == 1) return false;      // 单张无法组成刻子或对子
        if (cnt == 2)
        {
            if (pairFound) return false;  // 已有雀头，不能有第二个对子
            pairFound = true;
        }
        // cnt == 3: 刻子，合法
        // cnt == 4: 暗刻（未开杠），也视为合法
    }
    return true;
}

// ----------------------------------------------------------------------------
// IsQingYiSe: 清一色检测
// ----------------------------------------------------------------------------
// 条件：所有牌为同一种数牌花色（万/条/筒），不含字牌
// 判断：取第一张牌的花色，检查所有牌是否相同
// ----------------------------------------------------------------------------
bool FanCalc::IsQingYiSe(const std::vector<int>& tiles)
{
    if (tiles.empty()) return false;

    int firstSuit = TileCode::GetSuit(tiles[0]);
    if (firstSuit > 3) return false;  // 第一张就是字牌 → 不可能清一色

    for (size_t i = 1; i < tiles.size(); ++i)
    {
        if (TileCode::GetSuit(tiles[i]) != firstSuit) return false;
    }
    return true;
}

// ----------------------------------------------------------------------------
// IsHunYiSe: 混一色检测
// ----------------------------------------------------------------------------
// 条件：仅含一种数牌花色 + 字牌（两者都必须存在）
// 与清一色区别：混一色必须同时包含数牌和字牌
// 例：一万二万 + 东风南风 = 混一色
//     纯一万二万（无字牌）= 不算混一色（可能是清一色）
// ----------------------------------------------------------------------------
bool FanCalc::IsHunYiSe(const std::vector<int>& tiles)
{
    int numSuit = -1;    // 记录出现的数牌花色（-1 = 未发现）
    bool hasHonor = false;  // 是否包含字牌

    for (size_t i = 0; i < tiles.size(); ++i)
    {
        int suit = TileCode::GetSuit(tiles[i]);
        if (suit <= 3)
        {
            // 数牌：记录花色，检查是否与之前一致
            if (numSuit < 0)
            {
                numSuit = suit;       // 首次遇到数牌，记录花色
            }
            else if (numSuit != suit)
            {
                return false;         // 出现第二种数牌花色 → 不是混一色
            }
        }
        else
        {
            hasHonor = true;          // 风牌或箭牌
        }
    }
    // 必须同时包含数牌和字牌
    return numSuit >= 0 && hasHonor;
}

// ----------------------------------------------------------------------------
// IsZiYiSe: 字一色检测
// ----------------------------------------------------------------------------
// 条件：所有牌为字牌（风牌 suit=4 或箭牌 suit=5），不含任何数牌
// ----------------------------------------------------------------------------
bool FanCalc::IsZiYiSe(const std::vector<int>& tiles)
{
    for (size_t i = 0; i < tiles.size(); ++i)
    {
        if (TileCode::IsNumberTile(tiles[i])) return false;
    }
    return !tiles.empty();
}

// ----------------------------------------------------------------------------
// IsDaSiXi: 大四喜检测
// ----------------------------------------------------------------------------
// 条件：四种风牌（东401/南402/西403/北404）各至少 3 张（刻子或杠）
// 需要合并手牌和副露中的牌一起统计
// 大四喜是最高级别番型之一（8番）
// ----------------------------------------------------------------------------
bool FanCalc::IsDaSiXi(const std::vector<int>& hand,
                        const std::vector<Meld>& melds)
{
    // 合并统计所有牌（手牌 + 副露）
    std::map<int, int> allCounts;
    for (size_t i = 0; i < hand.size(); ++i)
        ++allCounts[hand[i]];
    for (size_t m = 0; m < melds.size(); ++m)
        for (size_t t = 0; t < melds[m].tiles.size(); ++t)
            ++allCounts[melds[m].tiles[t]];

    // 检查四种风牌各 >= 3 张
    for (int v = 1; v <= 4; ++v)
    {
        int code = TileCode::Encode(MahjongSuit::FENG, v);
        std::map<int, int>::const_iterator it = allCounts.find(code);
        int cnt = (it != allCounts.end()) ? it->second : 0;
        if (cnt < 3) return false;
    }
    return true;
}

// ----------------------------------------------------------------------------
// IsXiaoSiXi: 小四喜检测
// ----------------------------------------------------------------------------
// 条件：三种风牌各成刻（>= 3 张）+ 一种风牌成对（= 2 张，作雀头）
// 小四喜是大四喜的"降级版"（6番 vs 8番）
// 注意：大四喜和小四喜互斥，检测时大四喜优先
// ----------------------------------------------------------------------------
bool FanCalc::IsXiaoSiXi(const std::vector<int>& hand,
                          const std::vector<Meld>& melds)
{
    // 合并统计所有牌
    std::map<int, int> allCounts;
    for (size_t i = 0; i < hand.size(); ++i)
        ++allCounts[hand[i]];
    for (size_t m = 0; m < melds.size(); ++m)
        for (size_t t = 0; t < melds[m].tiles.size(); ++t)
            ++allCounts[melds[m].tiles[t]];

    int tripletCount = 0;  // 风刻数量
    int pairCount = 0;     // 风对数量

    for (int v = 1; v <= 4; ++v)
    {
        int code = TileCode::Encode(MahjongSuit::FENG, v);
        std::map<int, int>::const_iterator it = allCounts.find(code);
        int cnt = (it != allCounts.end()) ? it->second : 0;

        if (cnt >= 3) ++tripletCount;      // 刻子/杠
        else if (cnt == 2) ++pairCount;    // 对子（雀头）
    }

    // 恰好 3 个风刻 + 至少 1 个风对
    return tripletCount == 3 && pairCount >= 1;
}

// ----------------------------------------------------------------------------
// IsQingLong: 一条龙检测
// ----------------------------------------------------------------------------
// 条件：同一花色包含 1 到 9 各至少一张
// 即万/条/筒任一花色，拥有全部 9 个值
// 需要合并手牌和副露中的牌统计
// 实质上要求至少 3 个连续顺子：123 + 456 + 789
// ----------------------------------------------------------------------------
bool FanCalc::IsQingLong(const std::vector<int>& hand,
                          const std::vector<Meld>& melds)
{
    // 合并统计所有牌
    std::map<int, int> allCounts;
    for (size_t i = 0; i < hand.size(); ++i)
        ++allCounts[hand[i]];
    for (size_t m = 0; m < melds.size(); ++m)
        for (size_t t = 0; t < melds[m].tiles.size(); ++t)
            ++allCounts[melds[m].tiles[t]];

    // 检查万(1)/条(2)/筒(3) 任一花色是否包含 1-9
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
        if (hasAll) return true;  // 找到一条龙
    }
    return false;
}
