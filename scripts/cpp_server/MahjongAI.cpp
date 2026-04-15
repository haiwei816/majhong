// ============================================================================
// MahjongAI.cpp - AI 策略实现
// ============================================================================
//
// 本文件实现 MahjongAI 类中所有静态方法的具体策略逻辑。
//
// 整体设计思路:
//   AI 的核心是**价值评估 + 概率决策**的混合策略：
//   - 出牌阶段: 对每张手牌计算"保留价值分"，打出分值最低的牌
//   - 响应阶段: 按优先级（胡>杠>碰>吃）逐一判断，碰/吃使用概率+条件决策
//   - 摸牌阶段: 自摸/暗杠几乎必做，加杠按概率
//
// 各方法概览:
//   ChooseDiscard()      - 出牌入口，遍历手牌选最低保留分
//   EvalTileKeepValue()  - 单张保留价值评估（数量/位置/搭子/听牌）
//   DecideClaimAction()  - 他人出牌时的吃碰杠胡决策
//   ShouldPong()         - 是否值得碰牌（条件判断 + 概率）
//   ChooseBestChi()      - 从多个吃法中选最优（条件判断 + 概率）
//   DecideDrawAction()   - 摸牌后的自摸/暗杠/加杠决策
//
// C++98 严格模式, 允许使用 STL 容器
// ============================================================================

#include "MahjongAI.h"
#include <cstdlib>

// ============================================================================
// 辅助函数
// ============================================================================

/// 生成 [0.0, 1.0) 范围的简易随机浮点数
/// @note 精度为千分之一 (0.001)，对 AI 概率决策足够
/// @note 依赖 srand() 的外部初始化（通常在服务器启动时设置）
static float RandFloat()
{
    return (float)(rand() % 1000) / 1000.0f;
}

// ============================================================================
// 出牌策略 - ChooseDiscard
// ============================================================================
//
// 算法流程:
//   1. 统计手牌中每种牌的数量 → counts 映射
//   2. 遍历手牌，对每张牌调用 EvalTileKeepValue() 计算保留分
//   3. 选择保留分最低的牌打出
//
// 设计要点:
//   - 返回的是牌编码（tile code），不是数组索引
//   - 保留分越高 = 越想留着 = 越不应该打出
//   - 当多张牌保留分相同时，选索引靠前的（即先摸到的牌优先打出）
// ============================================================================

int MahjongAI::ChooseDiscard(const std::vector<int>& hand,
                             const std::vector<Meld>& melds)
{
    if (hand.empty()) return -1;

    // 统计每种牌的持有数量，供 EvalTileKeepValue 使用
    std::map<int, int> counts = TileWall::CountTiles(hand);

    // 计算每张牌的保留分, 选保留分最低的打出
    int bestIdx = 0;            // 最佳出牌的手牌索引
    int bestScore = 999999;     // 初始为极大值，确保第一张牌能被选中

    for (size_t i = 0; i < hand.size(); ++i)
    {
        int score = EvalTileKeepValue(hand[i], counts, hand, melds);
        if (score < bestScore)
        {
            bestScore = score;
            bestIdx = (int)i;
        }
    }

    return hand[bestIdx];   // 返回牌编码，而非索引
}

// ============================================================================
// 保留价值评估 - EvalTileKeepValue
// ============================================================================
//
// 评估一张牌的"保留价值"，分值越高越应该留着。
//
// 评估维度（累加制）:
//   ┌─────────────────┬────────┬──────────────────────────┐
//   │ 维度             │ 分值   │ 说明                     │
//   ├─────────────────┼────────┼──────────────────────────┤
//   │ 数量加分(刻子)   │ +40    │ 手中已有 3 张同种牌       │
//   │ 数量加分(对子)   │ +20    │ 手中已有 2 张同种牌       │
//   │ 位置加分(中张)   │ +5     │ 数牌 3-7                 │
//   │ 位置加分(次边)   │ +3     │ 数牌 2 或 8              │
//   │ 位置加分(边张)   │ +1     │ 数牌 1 或 9              │
//   │ 搭子加分(连张)   │ +8/张  │ 相邻牌存在               │
//   │ 搭子加分(间张)   │ +4/张  │ 隔一张的牌存在(无相邻牌)  │
//   │ 听牌减分         │ -100   │ 打出后能形成听牌          │
//   └─────────────────┴────────┴──────────────────────────┘
//
// 关键细节:
//   - 字牌(风牌/箭牌)单张不加位置分，鼓励优先打出孤张字牌
//   - "打出后听牌"检测：模拟移除该牌后调用 GetListening()
//   - 听牌减分 -100 权重极高，优先打出能让自己听牌的牌
//
// C++98 注意:
//   - std::map 的 const 版本不能用 operator[]（会插入默认值）
//   - 必须用 find() + const_iterator 安全访问
// ============================================================================

int MahjongAI::EvalTileKeepValue(int code, const std::map<int, int>& counts,
                                  const std::vector<int>& hand,
                                  const std::vector<Meld>& melds)
{
    int suit = TileCode::GetSuit(code);
    int value = TileCode::GetValue(code);

    // --- 安全获取该牌在手中的数量 ---
    // C++98: const map 不能用 []，必须用 find + const_iterator
    std::map<int, int>::const_iterator cntIt = counts.find(code);
    int cnt = (cntIt != counts.end()) ? cntIt->second : 0;
    int score = 0;

    // --- 维度1: 数量加分 ---
    // 同种牌越多，组成面子/对子的可能性越大
    if (cnt >= 3) score += 40;       // 已成刻子，极高保留价值
    else if (cnt == 2) score += 20;  // 已成对子，可做雀头或碰

    // --- 维度2: 位置加分（仅数牌） ---
    if (TileCode::IsNumberTile(code))
    {
        // 中张(3-7)能组成更多顺子，保留价值高
        // 边张(1,9)只能组成一种顺子，保留价值低
        if (value == 1 || value == 9)
            score += 1;             // 边张: 只能 123 或 789
        else if (value == 2 || value == 8)
            score += 3;             // 次边: 可组两种顺子
        else
            score += 5;             // 中张: 可组三种顺子

        // --- 维度3: 搭子加分 ---
        // 检查相邻牌和间隔牌的存在情况
        // 搭子 = 差一张即可组成顺子的两张牌组合
        int prev1Code = (value > 1) ? TileCode::Encode(suit, value - 1) : -1;  // 前一张
        int prev2Code = (value > 2) ? TileCode::Encode(suit, value - 2) : -1;  // 前两张
        int next1Code = (value < 9) ? TileCode::Encode(suit, value + 1) : -1;  // 后一张
        int next2Code = (value < 8) ? TileCode::Encode(suit, value + 2) : -1;  // 后两张

        // 安全查询每张相邻牌的持有数量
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

        // 连张: 相邻牌存在 → 已形成两面搭子，保留价值高
        if (prev1 > 0) score += 8;  // 如: 手持 56 → 5 的前一张 4 存在
        if (next1 > 0) score += 8;  // 如: 手持 56 → 6 的后一张 7 存在

        // 间张: 隔一张存在但相邻不存在 → 嵌张搭子，保留价值中等
        if (prev2 > 0 && prev1 == 0) score += 4;  // 如: 手持 5,3 但无 4
        if (next2 > 0 && next1 == 0) score += 4;  // 如: 手持 5,7 但无 6
    }
    else
    {
        // 字牌单张: 不加位置分，鼓励早期打出孤张字牌
        if (cnt == 1) score += 0;
    }

    // --- 维度4: 听牌检测 ---
    // 模拟打出该牌后，检查剩余手牌是否能听牌
    // 如果能听牌，大幅降低保留分（即优先打出这张牌）
    std::vector<int> testHand(hand);
    TileWall::RemoveFromHand(testHand, code);

    std::vector<int> listenResult = WinCheck::GetListening(testHand);
    if (!listenResult.empty())
    {
        score -= 100;  // 打出后能听牌, 优先打出（权重极高）
    }

    return score;
}

// ============================================================================
// 吃碰杠胡响应策略 - DecideClaimAction
// ============================================================================
//
// 当其他玩家打出一张牌时，AI 决定是否以及如何响应。
//
// 决策优先级（与规则优先级一致）:
//   1. 胡 (WIN)   → 无条件接受
//   2. 杠 (KONG)  → 无条件接受（明杠，4张同种牌）
//   3. 碰 (PONG)  → 条件判断（ShouldPong）
//   4. 吃 (CHI)   → 条件判断 + 选择最佳吃法（ChooseBestChi）
//   5. 过 (PASS)   → 以上都不满足时默认
//
// 参数说明:
//   @param hand              当前手牌
//   @param melds             已有副露
//   @param tile              他人打出的牌
//   @param availableActions  服务器给出的可选动作列表
//   @param chosenAction      [输出] 选择的动作
//   @param chosenChi         [输出] 如果选择吃，具体的吃牌组合
//   @return                  是否选择了非 PASS 的动作
// ============================================================================

bool MahjongAI::DecideClaimAction(const std::vector<int>& hand,
                                   const std::vector<Meld>& melds,
                                   int tile,
                                   const std::vector<ActionInfo>& availableActions,
                                   Action::Enum& chosenAction,
                                   ChiOption& chosenChi)
{
    // 默认为过
    chosenAction = Action::PASS;
    chosenChi = ChiOption();

    if (availableActions.empty()) return false;

    // --- 优先级1: 胡牌（无条件） ---
    for (size_t a = 0; a < availableActions.size(); ++a)
    {
        if (availableActions[a].action == Action::WIN)
        {
            chosenAction = Action::WIN;
            return true;
        }
    }

    // --- 优先级2: 明杠（无条件） ---
    // 明杠 = 手中已有3张，再吃第4张，增加番数
    for (size_t a = 0; a < availableActions.size(); ++a)
    {
        if (availableActions[a].action == Action::KONG)
        {
            chosenAction = Action::KONG;
            return true;
        }
    }

    // --- 优先级3: 碰（条件判断） ---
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

    // --- 优先级4: 吃（条件判断 + 最佳选择） ---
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

    // 所有动作都不满足条件 → PASS
    return false;
}

// ============================================================================
// 是否值得碰 - ShouldPong
// ============================================================================
//
// 碰牌的利弊分析:
//   利: 快速形成面子，减少需要的面子数
//   弊: 暴露手牌信息，失去门前清可能性
//
// 判断策略（按优先级）:
//   1. 字牌 → 一般值得碰（不参与顺子，碰了不亏）
//   2. 已有副露 → 倾向碰（已经不是门前清了）
//   3. 手牌 ≤ 10 张 → 倾向碰（接近听牌，加速）
//   4. 以上都不满足 → 70% 概率碰（引入随机性，避免被预测）
// ============================================================================

bool MahjongAI::ShouldPong(const std::vector<int>& hand,
                            const std::vector<Meld>& melds,
                            int tile)
{
    // 字牌（风牌/箭牌）不能组顺子，碰了不损失顺子可能性
    if (TileCode::IsHonorTile(tile)) return true;

    // 已有副露（非门前清），继续暴露也无额外损失
    if (!melds.empty()) return true;

    // 手牌较少，接近听牌阶段，加速组牌
    if ((int)hand.size() <= 10) return true;

    // 默认: 70% 概率碰，引入随机性
    return RandFloat() < 0.7f;
}

// ============================================================================
// 选择最佳吃法 - ChooseBestChi
// ============================================================================
//
// 吃牌的考量:
//   - 吃牌只能从上家（下家视角），限制更多
//   - 同一张牌可能有多种吃法（如 5万 可以 345/456/567）
//   - 当前实现选择第一个可用吃法（简化策略）
//
// 判断策略:
//   1. 已有 ≥2 个副露 → 倾向吃（接近完成）
//   2. 手牌 ≤ 7 张 → 倾向吃（加速听牌）
//   3. 以上都不满足 → 40% 概率吃（吃的优先级低于碰）
//
// @note 未来优化方向: 评估不同吃法对听牌数的影响，选择最优吃法
// ============================================================================

bool MahjongAI::ChooseBestChi(const std::vector<int>& hand,
                               const std::vector<Meld>& melds,
                               int tile,
                               const std::vector<ChiOption>& chiOptions,
                               ChiOption& bestChi)
{
    if (chiOptions.empty()) return false;

    // 副露较多，接近完成，积极吃牌
    if (melds.size() >= 2)
    {
        bestChi = chiOptions[0];    // 选第一个可用吃法
        return true;
    }

    // 手牌较少，加速听牌
    if ((int)hand.size() <= 7)
    {
        bestChi = chiOptions[0];
        return true;
    }

    // 默认: 40% 概率吃（比碰的 70% 更保守）
    if (RandFloat() < 0.4f)
    {
        bestChi = chiOptions[0];
        return true;
    }

    return false;   // 不吃
}

// ============================================================================
// 摸牌后决策 - DecideDrawAction
// ============================================================================
//
// 玩家摸牌后，服务器会检测可选动作（自摸胡/暗杠/加杠），
// AI 在此决定是否执行特殊动作，还是正常出牌。
//
// 决策优先级:
//   1. 自摸 (WIN)      → 无条件胡（摸到即胡）
//   2. 暗杠 (AN_KONG)  → 几乎必杠（4张同种牌，暗杠不暴露信息）
//   3. 加杠 (JIA_KONG) → 80% 概率（碰过的牌再摸到第4张）
//   4. 以上都不执行    → 返回 PASS，由调用方执行正常出牌流程
//
// @param outTile  [输出] 暗杠/加杠时需要指定哪张牌
// @return         选择的动作类型
// ============================================================================

Action::Enum MahjongAI::DecideDrawAction(const std::vector<int>& hand,
                                          const std::vector<Meld>& melds,
                                          const std::vector<ActionInfo>& availableActions,
                                          int& outTile)
{
    outTile = 0;
    if (availableActions.empty()) return Action::PASS;

    // --- 优先级1: 自摸胡（无条件） ---
    for (size_t a = 0; a < availableActions.size(); ++a)
    {
        if (availableActions[a].action == Action::WIN)
        {
            return Action::WIN;
        }
    }

    // --- 优先级2: 暗杠（几乎必杠） ---
    // 暗杠不暴露具体牌面，无信息损失，还能多摸一张
    for (size_t a = 0; a < availableActions.size(); ++a)
    {
        if (availableActions[a].action == Action::AN_KONG)
        {
            outTile = availableActions[a].tile;
            return Action::AN_KONG;
        }
    }

    // --- 优先级3: 加杠（80% 概率） ---
    // 加杠暴露信息（已碰过的牌），但能增加杠数和摸牌机会
    // 20% 概率不杠，保留灵活性（如可能拆碰做顺子）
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

    // 无特殊动作 → 返回 PASS，由外部执行正常出牌
    return Action::PASS;
}
