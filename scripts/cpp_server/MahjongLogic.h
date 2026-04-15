// ============================================================================
// MahjongLogic.h - 麻将核心算法库（纯函数集合）
// ============================================================================
//
// 【职责】
//   提供麻将游戏所需的全部纯算法：
//   - 牌墙操作（创建、洗牌、摸牌、排序、统计）
//   - 胡牌检测（标准型 N面子+1雀头、七对子）
//   - 听牌计算（遍历所有可能胡的牌）
//   - 副露判断（吃、碰、明杠、暗杠、加杠）
//   - 番型计算（10种番型检测 + 累加计分）
//
// 【设计原则】
//   - 全部为无状态纯函数，不含任何可变全局变量
//   - 线程安全：同一函数可被多个房间并发调用
//   - 输入输出均通过参数传递，无副作用
//   - 按功能域划分为 4 个 namespace：
//     TileWall / WinCheck / MeldCheck / FanCalc
//
// 【依赖关系】
//   MahjongDefs.h（牌编码、枚举、常量）
//      ↓
//   MahjongLogic.h（本文件，纯算法）
//      ↓
//   MahjongPlayer.h / MahjongRoom.h / MahjongAI.h（业务层调用算法）
//
// 【C++98 约束】
//   - 不使用 auto、nullptr、lambda、std::thread
//   - 允许使用 std::vector、std::map、std::string 等 STL 容器
//
// ============================================================================

#ifndef MAHJONG_LOGIC_H
#define MAHJONG_LOGIC_H

#include "MahjongDefs.h"
#include <vector>
#include <map>

// ============================================================================
// TileWall - 牌墙操作
// ============================================================================
//
// 管理 136 张麻将牌的创建、洗牌、摸牌等基础操作。
//
// 典型调用流程：
//   1. Create()    → 生成一副完整的 136 张牌
//   2. Shuffle()   → Fisher-Yates 原地洗牌
//   3. Draw()      → 从牌墙尾部摸牌（重复调用）
//   4. SortHand()  → 摸牌后排序手牌（方便显示和算法处理）
//
// ============================================================================
namespace TileWall {

    /// 创建一副完整的 136 张麻将牌
    /// 包含：万(101-109) × 4、条(201-209) × 4、筒(301-309) × 4、
    ///       风(401-404) × 4、箭(501-503) × 4
    /// 返回：未洗牌的有序牌组
    std::vector<int> Create();

    /// Fisher-Yates 洗牌算法（原地操作，O(n) 时间复杂度）
    /// @param tiles  要洗的牌组（会被原地修改）
    /// 注意：内部使用 rand()，调用前应 srand() 设置随机种子
    void Shuffle(std::vector<int>& tiles);

    /// 从牌墙尾部摸一张牌
    /// @param wall  牌墙（会 pop_back 移除最后一张）
    /// @return 摸到的牌编码；牌墙为空返回 -1
    /// 复杂度：O(1)（从尾部取牌避免数组移位）
    int Draw(std::vector<int>& wall);

    /// 对手牌进行升序排序
    /// @param hand  手牌数组（原地排序）
    /// 排序后同花色的牌相邻，方便顺子检测和 UI 显示
    void SortHand(std::vector<int>& hand);

    /// 从手牌中移除一张指定牌
    /// @param hand      手牌数组（会被修改）
    /// @param tileCode  要移除的牌编码
    /// @return 是否成功移除（false 表示手牌中没有该牌）
    /// 注意：只移除第一张匹配的牌，不会移除所有同编码牌
    bool RemoveFromHand(std::vector<int>& hand, int tileCode);

    /// 统计手牌中每种牌的数量
    /// @param hand  手牌数组（只读）
    /// @return map<牌编码, 数量>
    /// 例：手牌 {101,101,102} → {101:2, 102:1}
    std::map<int, int> CountTiles(const std::vector<int>& hand);

} // namespace TileWall

// ============================================================================
// WinCheck - 胡牌检测
// ============================================================================
//
// 支持两种胡牌型：
//   1. 标准型：N 个面子（刻子/顺子）+ 1 个雀头（对子）
//      - 手牌张数必须满足 3n+2（如 14 张 = 4面子+1雀头）
//   2. 七对子：7 个对子，共 14 张
//
// 算法核心：
//   CheckStandardWin 使用回溯法——
//     遍历每种牌尝试作为雀头（减去 2 张），
//     然后递归地从剩余牌中移除面子（刻子优先、顺子其次），
//     若能全部移除则胡牌成立。
//
// ============================================================================
namespace WinCheck {

    /// 检查手牌是否能胡牌（标准型 或 七对子）
    /// @param hand  完整手牌（应为 3n+2 张，如 14 张）
    /// @return 是否能胡
    /// 注意：hand 张数不满足 3n+2 时直接返回 false
    bool CanWin(const std::vector<int>& hand);

    /// 标准型胡牌检测：N面子 + 1雀头
    /// @param counts  牌计数表（会被临时修改后恢复）
    /// @return 是否满足标准胡牌型
    /// 内部遍历所有牌种尝试作为雀头，配合 RemoveMelds 递归检测
    bool CheckStandardWin(std::map<int, int>& counts);

    /// 七对子检测
    /// @param counts     牌计数表（只读）
    /// @param totalCount 手牌总数（必须为 14）
    /// @return 是否满足七对子型（7 个对子）
    /// 规则：每种牌数量必须为偶数（0/2/4），对子总数恰好为 7
    bool CheckSevenPairs(const std::map<int, int>& counts, int totalCount);

    /// 递归移除面子（回溯法核心）
    /// @param counts    牌计数表（会被临时修改，回溯时恢复）
    /// @param allKinds  所有牌种列表（用于遍历顺序）
    /// @param startIdx  从 allKinds 的第几个位置开始搜索
    /// @return 是否能将所有牌移除（true = 全部组成面子）
    ///
    /// 算法：
    ///   1. 找到第一张数量 > 0 的牌
    ///   2. 尝试刻子：减 3 → 递归 → 回溯加 3
    ///   3. 尝试顺子：减 (x, x+1, x+2) 各 1 → 递归 → 回溯
    ///   4. 都不行返回 false
    bool RemoveMelds(std::map<int, int>& counts,
                     const std::vector<int>& allKinds, int startIdx);

    /// 获取听牌列表（当前手牌差一张即可胡的所有牌）
    /// @param hand  手牌（应为 3n+1 张，如 13 张，即等待摸牌状态）
    /// @return 能使手牌胡牌的所有牌编码
    ///
    /// 算法：遍历所有 34 种牌，逐一加入手牌测试 CanWin
    /// 复杂度：O(34 × 胡牌检测复杂度)，实际很快（< 1ms）
    std::vector<int> GetListening(const std::vector<int>& hand);

} // namespace WinCheck

// ============================================================================
// MeldCheck - 吃碰杠判断
// ============================================================================
//
// 判断玩家对他人打出的牌（或自己摸的牌）可以进行哪些副露操作。
//
// 规则要点：
//   - 吃（Chi）：仅数牌、仅下家（上家打出的牌）可吃
//   - 碰（Pong）：手里有 2 张相同牌即可碰
//   - 明杠（MingKong）：手里有 3 张 + 他人打出 1 张
//   - 暗杠（AnKong）：手里有 4 张相同牌（自摸后操作）
//   - 加杠（JiaKong）：已有碰的副露 + 自己再摸到第 4 张
//
// ============================================================================
namespace MeldCheck {

    /// 判断能否吃指定牌，并返回所有可吃的组合
    /// @param hand  手牌（只读）
    /// @param tile  被打出的牌
    /// @return 所有合法的吃牌组合（ChiOption 列表）
    ///
    /// 吃牌三种情况（tile 在顺子中的位置）：
    ///   - 作左：tile, tile+1, tile+2
    ///   - 作中：tile-1, tile, tile+1
    ///   - 作右：tile-2, tile-1, tile
    /// 仅数牌（suit 1-3）可吃，字牌不可吃
    std::vector<ChiOption> CanChi(const std::vector<int>& hand, int tile);

    /// 判断能否碰（手里有 >= 2 张相同牌）
    bool CanPong(const std::vector<int>& hand, int tile);

    /// 判断能否明杠（手里有 >= 3 张相同牌 + 别人打出 1 张）
    bool CanMingKong(const std::vector<int>& hand, int tile);

    /// 判断能否暗杠（手里有 4 张相同牌，摸牌后自行操作）
    /// @return 可暗杠的所有牌编码列表（可能同时有多种暗杠选择）
    std::vector<int> CanAnKong(const std::vector<int>& hand);

    /// 判断能否加杠（已碰的副露 + 自己再摸到同牌）
    /// @param hand   手牌
    /// @param melds  已有的副露列表
    /// @return 可加杠的所有牌编码列表
    std::vector<int> CanJiaKong(const std::vector<int>& hand,
                                const std::vector<Meld>& melds);

} // namespace MeldCheck

// ============================================================================
// FanCalc - 番型计算
// ============================================================================
//
// 检测胡牌手牌中包含的所有番型，计算总番数和总分。
//
// 【番型列表与番值】（定义在 MahjongDefs.h 的 FAN_TABLE 中）
//   ┌──────────┬────┬────────────────────────────┐
//   │ 番型     │ 番 │ 说明                       │
//   ├──────────┼────┼────────────────────────────┤
//   │ 平胡     │  1 │ 兜底番（无其他番型时）      │
//   │ 自摸     │  1 │ 自己摸到胡牌               │
//   │ 碰碰胡   │  2 │ 全部刻子/杠 + 雀头         │
//   │ 混一色   │  2 │ 一种数牌 + 字牌             │
//   │ 一条龙   │  2 │ 同花色 1-9 各至少一张       │
//   │ 清一色   │  4 │ 仅含一种数牌花色            │
//   │ 七对子   │  4 │ 7 个对子                   │
//   │ 小四喜   │  6 │ 三种风刻 + 一种风对         │
//   │ 字一色   │  8 │ 全部为字牌（风 + 箭）       │
//   │ 大四喜   │  8 │ 四种风牌各成刻/杠           │
//   └──────────┴────┴────────────────────────────┘
//
// 【计分公式】
//   totalScore = BASE_SCORE(8) × totalFan
//   番型可叠加（如清一色 + 自摸 = 5番 → 8 × 5 = 40 分）
//
// 【互斥规则】
//   - 清一色 与 混一色 互斥（清一色优先级更高）
//   - 大四喜 与 小四喜 互斥（大四喜优先级更高）
//   - 有任何番型时不算平胡（平胡仅作兜底）
//
// ============================================================================
namespace FanCalc {

    /// 计算番数和总分（番型检测主入口）
    /// @param hand     手牌（含胡的那张牌）
    /// @param melds    副露列表
    /// @param winTile  胡的那张牌
    /// @param isZiMo   是否自摸
    /// @return FanResult 包含所有命中的番型列表、总番数、总分
    FanResult CalcScore(const std::vector<int>& hand,
                        const std::vector<Meld>& melds,
                        int winTile, bool isZiMo);

    // --- 各番型判断函数（内部使用，公开供单元测试） ---

    /// 碰碰胡：所有面子为刻子/杠，无顺子
    bool IsPongPong(const std::vector<int>& hand,
                    const std::vector<Meld>& melds);

    /// 清一色：所有牌为同一种数牌花色（万/条/筒），不含字牌
    bool IsQingYiSe(const std::vector<int>& tiles);

    /// 混一色：一种数牌花色 + 字牌（必须两者都有）
    bool IsHunYiSe(const std::vector<int>& tiles);

    /// 字一色：所有牌为字牌（风牌 + 箭牌），不含数牌
    bool IsZiYiSe(const std::vector<int>& tiles);

    /// 大四喜：四种风牌（东南西北）各成刻子或杠
    bool IsDaSiXi(const std::vector<int>& hand,
                  const std::vector<Meld>& melds);

    /// 小四喜：三种风牌成刻/杠 + 一种风牌成对（雀头）
    bool IsXiaoSiXi(const std::vector<int>& hand,
                    const std::vector<Meld>& melds);

    /// 一条龙：同一花色包含 1 到 9 各至少一张
    bool IsQingLong(const std::vector<int>& hand,
                    const std::vector<Meld>& melds);

} // namespace FanCalc

#endif // MAHJONG_LOGIC_H
