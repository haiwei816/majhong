// ============================================================================
// MahjongAI.h - AI 策略：出牌选择、吃碰杠胡响应、摸牌后决策
// ============================================================================
// 对应 Lua 端 AI.lua 的完整移植
// C++98 严格模式, 允许使用 STL 容器
// ============================================================================

#ifndef MAHJONG_AI_H
#define MAHJONG_AI_H

#include "MahjongDefs.h"
#include "MahjongLogic.h"
#include <vector>
#include <map>

namespace MahjongAI {

    // 选择要打出的牌
    // 返回: 要打出的牌编码, 无牌返回 -1
    int ChooseDiscard(const std::vector<int>& hand,
                      const std::vector<Meld>& melds);

    // 决定对打出牌的响应（吃/碰/杠/胡/过）
    // chosenAction: 输出选择的动作
    // chosenChi: 输出吃牌组合（仅吃牌有效）
    // 返回: true 表示选择了非 PASS 动作
    bool DecideClaimAction(const std::vector<int>& hand,
                           const std::vector<Meld>& melds,
                           int tile,
                           const std::vector<ActionInfo>& availableActions,
                           Action::Enum& chosenAction,
                           ChiOption& chosenChi);

    // 摸牌后决定是否自摸/暗杠/加杠
    // 返回: 选择的动作, 无特殊动作返回 Action::PASS
    Action::Enum DecideDrawAction(const std::vector<int>& hand,
                                  const std::vector<Meld>& melds,
                                  const std::vector<ActionInfo>& availableActions,
                                  int& outTile);

    // --- 内部评估函数 ---

    // 评估一张牌的保留价值（越高越值得保留）
    int EvalTileKeepValue(int code, const std::map<int, int>& counts,
                          const std::vector<int>& hand,
                          const std::vector<Meld>& melds);

    // 判断是否值得碰
    bool ShouldPong(const std::vector<int>& hand,
                    const std::vector<Meld>& melds,
                    int tile);

    // 选择最佳吃法
    // 返回: 是否有选择吃
    bool ChooseBestChi(const std::vector<int>& hand,
                       const std::vector<Meld>& melds,
                       int tile,
                       const std::vector<ChiOption>& chiOptions,
                       ChiOption& bestChi);

} // namespace MahjongAI

#endif // MAHJONG_AI_H
