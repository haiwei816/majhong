// ============================================================================
// MahjongAI.h - AI 策略：出牌选择、吃碰杠胡响应、摸牌后决策
// ============================================================================
//
// 【职责】
//   为 AI 托管玩家提供完整的决策能力：
//   1. ChooseDiscard    - 选择要打出的牌（出牌策略）
//   2. DecideClaimAction - 对他人打出的牌做出响应（吃/碰/杠/胡/过）
//   3. DecideDrawAction  - 摸牌后决定是否自摸/暗杠/加杠
//
// 【策略概述】
//   当前实现为"中等难度 AI"，采用启发式评估 + 随机化：
//
//   出牌策略（EvalTileKeepValue）：
//     评估每张手牌的"保留价值"，打出价值最低的牌。
//     评估维度：
//       - 数量分（对子+20, 刻子+40）
//       - 位置分（中间值 > 边张 > 幺九）
//       - 搭子分（相邻牌 +8, 间张 +4）
//       - 听牌加成（打出后能听牌 -100，优先打出）
//
//   响应策略：
//     优先级：胡 > 杠 > 碰(概率) > 吃(概率) > 过
//     碰/吃引入随机概率，避免 AI 行为过于机械
//
//   摸牌后策略：
//     优先级：自摸 > 暗杠 > 加杠(80%) > 出牌
//
// 【设计原则】
//   - 无状态纯函数（namespace 而非 class）
//   - 所有决策仅基于当前手牌、副露和可选动作
//   - 不持有游戏历史或其他玩家信息（简化 AI，防作弊）
//   - 可被 MahjongRoom 或 GameServerHandler 直接调用
//
// 【扩展方向】
//   - 牌效率计算（向听数优化）
//   - 防守策略（危险牌判断）
//   - 对手手牌推测（基于弃牌分析）
//   - 多难度级别（初级/中级/高级）
//
// C++98 严格模式, 允许使用 STL 容器
//
// ============================================================================

#ifndef MAHJONG_AI_H
#define MAHJONG_AI_H

#include "MahjongDefs.h"
#include "MahjongLogic.h"
#include <vector>
#include <map>

namespace MahjongAI {

    // ========================================================================
    // 核心决策接口
    // ========================================================================

    /// 选择要打出的牌（出牌策略）
    /// @param hand   当前手牌
    /// @param melds  当前副露
    /// @return 要打出的牌编码；手牌为空返回 -1
    ///
    /// 算法：
    ///   1. 计算每张手牌的保留价值（EvalTileKeepValue）
    ///   2. 选出保留价值最低的牌打出
    ///   3. 考虑听牌优化（打出后能听牌的牌有额外减分）
    int ChooseDiscard(const std::vector<int>& hand,
                      const std::vector<Meld>& melds);

    /// 决定对他人打出牌的响应（吃/碰/杠/胡/过）
    /// @param hand              当前手牌
    /// @param melds             当前副露
    /// @param tile              被打出的牌
    /// @param availableActions  可选的动作列表（由 MahjongRoom 提供）
    /// @param[out] chosenAction 输出选择的动作
    /// @param[out] chosenChi    输出吃牌组合（仅吃牌时有效）
    /// @return true = 选择了非 PASS 动作
    ///
    /// 决策优先级：胡 > 杠 > 碰(启发式判断) > 吃(概率) > 过
    bool DecideClaimAction(const std::vector<int>& hand,
                           const std::vector<Meld>& melds,
                           int tile,
                           const std::vector<ActionInfo>& availableActions,
                           Action::Enum& chosenAction,
                           ChiOption& chosenChi);

    /// 摸牌后决定是否执行特殊动作（自摸/暗杠/加杠）
    /// @param hand              当前手牌（含刚摸的牌）
    /// @param melds             当前副露
    /// @param availableActions  可选的动作列表（由 MahjongRoom 提供）
    /// @param[out] outTile      输出操作的牌编码（杠牌时有效）
    /// @return 选择的动作类型；无特殊动作返回 Action::PASS（意为正常出牌）
    ///
    /// 决策优先级：自摸(必胡) > 暗杠(必杠) > 加杠(80%) > 出牌
    Action::Enum DecideDrawAction(const std::vector<int>& hand,
                                  const std::vector<Meld>& melds,
                                  const std::vector<ActionInfo>& availableActions,
                                  int& outTile);

    // ========================================================================
    // 内部评估函数（公开供调试和单元测试）
    // ========================================================================

    /// 评估一张牌的保留价值（越高越值得保留，打出优先打低分的）
    /// @param code    牌编码
    /// @param counts  手牌计数表（const 引用）
    /// @param hand    完整手牌
    /// @param melds   副露
    /// @return 保留价值分数
    ///
    /// 评分规则：
    ///   - 刻子(3张)  +40
    ///   - 对子(2张)  +20
    ///   - 中间数牌(3-7) +5, 次边(2,8) +3, 幺九(1,9) +1
    ///   - 相邻牌存在  +8（形成搭子）
    ///   - 间张存在    +4（隔一张有牌）
    ///   - 打出后能听牌 -100（强烈倾向打出）
    ///   - 字牌单张    +0（最容易被打出）
    int EvalTileKeepValue(int code, const std::map<int, int>& counts,
                          const std::vector<int>& hand,
                          const std::vector<Meld>& melds);

    /// 启发式判断是否值得碰
    /// @return true = 决定碰
    ///
    /// 判断规则：
    ///   - 字牌 → 一般碰（字牌对子难自摸成刻）
    ///   - 已有副露 → 碰（接近胡牌）
    ///   - 手牌 <= 10 张 → 碰（牌少时副露价值高）
    ///   - 默认 70% 概率碰
    bool ShouldPong(const std::vector<int>& hand,
                    const std::vector<Meld>& melds,
                    int tile);

    /// 选择最佳吃法
    /// @param chiOptions  所有可吃的组合
    /// @param[out] bestChi 输出最佳吃牌组合
    /// @return true = 决定吃
    ///
    /// 判断规则：
    ///   - 已有 >= 2 组副露 → 吃（快攻策略）
    ///   - 手牌 <= 7 张 → 吃（牌少时优先组合）
    ///   - 默认 40% 概率吃
    bool ChooseBestChi(const std::vector<int>& hand,
                       const std::vector<Meld>& melds,
                       int tile,
                       const std::vector<ChiOption>& chiOptions,
                       ChiOption& bestChi);

} // namespace MahjongAI

#endif // MAHJONG_AI_H
