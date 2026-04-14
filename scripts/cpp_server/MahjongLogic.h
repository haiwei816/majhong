// ============================================================================
// MahjongLogic.h - 纯算法类：洗牌、胡牌检测、番型计算、吃碰杠判断
// ============================================================================
// 无状态纯函数集合，线程安全（不含任何可变状态）
// C++98 严格模式, 允许使用 STL 容器
// ============================================================================

#ifndef MAHJONG_LOGIC_H
#define MAHJONG_LOGIC_H

#include "MahjongDefs.h"
#include <vector>
#include <map>

// ============================================================================
// 牌墙操作
// ============================================================================
namespace TileWall {

    // 创建一副完整的136张麻将牌
    std::vector<int> Create();

    // Fisher-Yates 洗牌（原地操作）
    void Shuffle(std::vector<int>& tiles);

    // 从牌墙尾部摸一张牌（pop_back，O(1)）
    // 返回: 牌编码, 无牌返回 -1
    int Draw(std::vector<int>& wall);

    // 手牌排序（升序）
    void SortHand(std::vector<int>& hand);

    // 从手牌中移除一张指定牌
    // 返回: 是否成功移除
    bool RemoveFromHand(std::vector<int>& hand, int tileCode);

    // 统计手牌中每种牌的数量
    std::map<int, int> CountTiles(const std::vector<int>& hand);

} // namespace TileWall

// ============================================================================
// 胡牌检测
// ============================================================================
namespace WinCheck {

    // 检查手牌是否胡牌（标准型 或 七对子）
    bool CanWin(const std::vector<int>& hand);

    // 标准胡牌检测：N面子 + 1对子
    bool CheckStandardWin(std::map<int, int>& counts);

    // 七对子检测
    bool CheckSevenPairs(const std::map<int, int>& counts, int totalCount);

    // 递归移除面子
    bool RemoveMelds(std::map<int, int>& counts,
                     const std::vector<int>& allKinds, int startIdx);

    // 获取听牌列表
    // hand: 手牌 (3n+1张, 即等待摸牌状态)
    std::vector<int> GetListening(const std::vector<int>& hand);

} // namespace WinCheck

// ============================================================================
// 吃碰杠判断
// ============================================================================
namespace MeldCheck {

    // 判断能否吃（仅数牌, 仅上家的牌可吃）
    // 返回: 可吃的组合列表
    std::vector<ChiOption> CanChi(const std::vector<int>& hand, int tile);

    // 判断能否碰
    bool CanPong(const std::vector<int>& hand, int tile);

    // 判断能否明杠（手里有3张相同的牌 + 别人打出1张）
    bool CanMingKong(const std::vector<int>& hand, int tile);

    // 判断能否暗杠（手里有4张相同的牌）
    // 返回: 可暗杠的牌编码列表
    std::vector<int> CanAnKong(const std::vector<int>& hand);

    // 判断能否加杠（已碰的牌, 手里再摸到一张）
    // 返回: 可加杠的牌编码列表
    std::vector<int> CanJiaKong(const std::vector<int>& hand,
                                const std::vector<Meld>& melds);

} // namespace MeldCheck

// ============================================================================
// 番型计算
// ============================================================================
namespace FanCalc {

    // 计算番数和总分
    // hand: 手牌（含胡的那张牌）
    // melds: 副露
    // winTile: 胡的那张牌
    // isZiMo: 是否自摸
    FanResult CalcScore(const std::vector<int>& hand,
                        const std::vector<Meld>& melds,
                        int winTile, bool isZiMo);

    // --- 内部判断函数 ---

    // 碰碰胡
    bool IsPongPong(const std::vector<int>& hand,
                    const std::vector<Meld>& melds);

    // 清一色
    bool IsQingYiSe(const std::vector<int>& tiles);

    // 混一色
    bool IsHunYiSe(const std::vector<int>& tiles);

    // 字一色
    bool IsZiYiSe(const std::vector<int>& tiles);

    // 大四喜（四风刻/杠）
    bool IsDaSiXi(const std::vector<int>& hand,
                  const std::vector<Meld>& melds);

    // 小四喜（三风刻 + 一风对）
    bool IsXiaoSiXi(const std::vector<int>& hand,
                    const std::vector<Meld>& melds);

    // 一条龙（同花色 1-9）
    bool IsQingLong(const std::vector<int>& hand,
                    const std::vector<Meld>& melds);

} // namespace FanCalc

#endif // MAHJONG_LOGIC_H
