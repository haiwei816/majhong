// ============================================================================
// MahjongRoom.h - 房间对象：状态机、回合管理、服务器权威逻辑
// ============================================================================
//
// 【职责】
//   MahjongRoom 是整个麻将游戏的核心控制器，负责：
//   - 状态机管理（WAITING → DEALING → PLAYER_TURN ↔ CLAIMING → ROUND_END）
//   - 回合流程控制（发牌 → 摸牌 → 出牌 → 响应 → 结算）
//   - 玩家操作路由（出牌、吃碰杠胡、自摸、暗杠、加杠）
//   - 响应冲突裁决（多人同时响应时按优先级裁决）
//   - 得分结算（放铳/自摸/流局三种模式）
//   - 游戏事件通知（通过观察者模式广播给 GameServerHandler）
//
// 【状态机流转图】
//
//   WAITING ──→ DEALING ──→ PLAYER_TURN ←──→ CLAIMING
//                                │                │
//                                ↓                ↓
//                           ROUND_END ←──── (胡牌/流局)
//
//   WAITING:      等待玩家就绪
//   DEALING:      发牌阶段（自动，瞬间完成）
//   PLAYER_TURN:  当前玩家的回合（出牌/自摸/暗杠/加杠）
//   CLAIMING:     等待其他玩家响应打出的牌（吃/碰/杠/胡/过）
//   ROUND_END:    一局结束，等待下一局或结算
//
// 【一个回合的完整流程】
//
//   1. NextTurn()  → 切换到下一位玩家，摸牌
//   2. [玩家回合]  → 可以出牌 / 自摸 / 暗杠 / 加杠
//   3. OnDiscard() → 打出一张牌
//   4. CheckClaims() → 检查其他玩家能否吃/碰/杠/胡
//      - 有人能操作 → 进入 CLAIMING 状态，等待响应
//      - 无人能操作 → 直接 NextTurn()
//   5. [CLAIMING]  → 收集所有待响应玩家的选择
//   6. ResolveClaims() → 按优先级裁决：胡 > 杠 > 碰 > 吃 > 过
//   7. ExecuteAction() → 执行获胜的动作
//      - 胡牌 → SettleWin() → ROUND_END
//      - 杠 → 摸牌，进入新回合
//      - 碰/吃 → 不摸牌，直接进入该玩家的回合
//   8. 回到步骤 2
//
// 【响应优先级裁决】
//   当多个玩家同时对一张打出的牌有操作时，按以下优先级裁决：
//     胡(10) > 杠(3) > 碰(2) > 吃(1) > 过(0)
//   优先级由 MahjongDefs.h 中的 GetActionPriority() 定义
//
// 【服务器权威】
//   - 所有操作先在服务端验证合法性，非法操作返回 false
//   - 客户端只能发送操作请求，不能直接修改游戏状态
//   - 随机数（洗牌）在服务端生成，客户端无法预测
//
// 【依赖关系】
//   MahjongDefs.h   → 枚举/常量/数据结构
//   MahjongLogic.h  → 纯算法（胡牌检测、番型计算等）
//   MahjongPlayer.h → 玩家状态结构体
//   MahjongRoom.h   → 本文件（房间控制器）
//
// C++98 严格模式, 允许使用 STL 容器
//
// ============================================================================

#ifndef MAHJONG_ROOM_H
#define MAHJONG_ROOM_H

#include "MahjongDefs.h"
#include "MahjongLogic.h"
#include "MahjongPlayer.h"
#include <vector>
#include <map>

// 前向声明
class MahjongAI;

// ============================================================================
// MahjongRoom - 房间对象
// ============================================================================
class MahjongRoom {
public:
    // ========================================================================
    // 构造 / 析构
    // ========================================================================
    MahjongRoom();
    ~MahjongRoom();

    // ========================================================================
    // 初始化
    // ========================================================================

    /// 初始化房间
    /// @param playerCount  玩家人数（通常为 4）
    /// @param listener     事件回调接口（由 GameServerHandler 实现）
    /// 内部会重置所有玩家状态，分配座位和座风
    void Init(int playerCount, IGameEventListener* listener);

    /// 设置玩家信息（在 Init 之后、StartRound 之前调用）
    /// @param idx      座位索引 (0-3)
    /// @param userId   外部用户ID
    /// @param isHuman  是否真人玩家
    void SetPlayerInfo(int idx, int userId, bool isHuman);

    // ========================================================================
    // 开局
    // ========================================================================

    /// 开始一局新的游戏
    /// 流程：
    ///   1. 创建并洗牌（136 张）
    ///   2. 每人发 13 张
    ///   3. 庄家摸第 14 张
    ///   4. 进入 PLAYER_TURN 状态
    ///   5. 通知 EVT_GAME_START 和 EVT_TURN_START
    void StartRound();

    // ========================================================================
    // 玩家操作入口（由 GameServerHandler 调用）
    // ========================================================================
    // 所有操作都会先验证合法性（状态检查 + 参数校验）
    // 返回 false 表示操作非法（不在该玩家的回合、手牌中没有该牌等）

    /// 玩家出牌
    /// @param playerIdx  玩家座位索引
    /// @param tileCode   要打出的牌编码
    /// @return 操作是否合法
    /// 前置条件：state == PLAYER_TURN && playerIdx == currentPlayer
    /// 后续流程：CheckClaims → CLAIMING 或 NextTurn
    bool OnDiscard(int playerIdx, int tileCode);

    /// 玩家提交吃碰杠胡/过 响应
    /// @param playerIdx  玩家座位索引
    /// @param action     选择的动作（CHI/PONG/KONG/WIN/PASS）
    /// @param chiChoice  吃牌组合（仅 CHI 时有效）
    /// @return 操作是否合法
    /// 前置条件：state == CLAIMING && 该玩家有待响应
    /// 当所有待响应玩家都已响应后，自动调用 ResolveClaims
    bool OnDeclareAction(int playerIdx, Action::Enum action,
                         const ChiOption& chiChoice);

    /// 玩家宣布自摸
    /// @param playerIdx  玩家座位索引
    /// @return 操作是否合法
    /// 前置条件：state == PLAYER_TURN && 手牌能胡
    bool OnZiMo(int playerIdx);

    /// 玩家暗杠
    /// @param playerIdx  玩家座位索引
    /// @param tileCode   要暗杠的牌编码（手牌中有 4 张）
    /// @return 操作是否合法
    /// 后续流程：杠后从牌墙摸一张牌
    bool OnAnKong(int playerIdx, int tileCode);

    /// 玩家加杠（碰升级为杠）
    /// @param playerIdx  玩家座位索引
    /// @param tileCode   要加杠的牌编码
    /// @return 操作是否合法
    /// 后续流程：杠后从牌墙摸一张牌
    bool OnJiaKong(int playerIdx, int tileCode);

    // ========================================================================
    // 查询接口（只读，不修改状态）
    // ========================================================================

    /// 获取玩家摸牌后的可用操作列表（自摸/暗杠/加杠）
    /// @param playerIdx  玩家座位索引
    /// @return 可执行的操作列表
    /// 注意：仅在 PLAYER_TURN 且是当前玩家时返回有效结果
    std::vector<ActionInfo> GetAvailableActions(int playerIdx);

    /// 获取牌墙剩余张数
    int GetWallRemaining() const { return (int)wall_.size(); }

    /// 获取当前游戏状态
    GameState::Enum GetState() const { return state_; }

    /// 获取当前回合玩家索引
    int GetCurrentPlayer() const { return currentPlayer_; }

    /// 获取指定玩家数据（只读引用）
    const MahjongPlayer& GetPlayer(int idx) const { return players_[idx]; }

    /// 获取庄家索引
    int GetDealer() const { return dealer_; }

    /// 获取上一次结算信息
    const ScoreSettlement& GetLastSettlement() const { return lastSettlement_; }

    // ========================================================================
    // AI 辅助接口（公开供 AI 模块查询）
    // ========================================================================

    /// 获取当前被打出等待响应的牌编码（CLAIMING 状态下有效）
    int GetDiscardTile() const { return discardTile_; }

    /// 获取打出牌的玩家索引
    int GetDiscardPlayer() const { return discardPlayer_; }

    /// 获取当前玩家刚摸到的牌（PLAYER_TURN 状态下有效）
    int GetDrawnTile() const { return drawnTile_; }

private:
    // ========================================================================
    // 私有状态
    // ========================================================================

    GameState::Enum state_;         ///< 当前游戏状态
    int     playerCount_;           ///< 玩家人数（通常为 4）
    int     currentPlayer_;         ///< 当前回合玩家索引 (0-based)
    int     dealer_;                ///< 庄家索引 (0-based)
    int     turnCount_;             ///< 回合计数（用于流局判定等）

    // --- 牌墙 ---
    std::vector<int> wall_;         ///< 牌墙（从尾部摸牌）

    // --- 玩家数组 ---
    MahjongPlayer players_[MahjongConfig::PLAYER_COUNT];  ///< 4 位玩家的状态

    // --- 出牌 & 响应状态 ---
    int     discardTile_;           ///< 当前被打出的牌（CLAIMING 阶段）
    int     discardPlayer_;         ///< 打出牌的玩家索引
    int     drawnTile_;             ///< 当前玩家刚摸到的牌

    /// 待响应玩家表：playerIdx → 是否需要响应
    std::map<int, bool>             hasPendingClaim_;
    /// 已收集的响应：playerIdx → 玩家的选择
    std::map<int, ClaimResponse>    claimResponses_;
    /// 每个待响应玩家的可选动作（缓存，用于校验合法性）
    std::map<int, std::vector<ActionInfo> > pendingActions_;

    // --- 结算 ---
    ScoreSettlement lastSettlement_;  ///< 最近一局的结算记录

    // --- 事件回调 ---
    IGameEventListener* listener_;   ///< 观察者接口（由外部设置，不 delete）

    // ========================================================================
    // 私有方法
    // ========================================================================

    /// 发送游戏事件通知
    /// @param evt  事件数据（类型 + 参数）
    /// 通过 listener_->OnGameEvent(evt) 广播给外部系统
    void Notify(const GameEventData& evt);

    /// 检查其他玩家对打出牌的可操作性（吃/碰/杠/胡）
    /// @param tile         被打出的牌
    /// @param discarderIdx 打出牌的玩家
    /// 如有可操作玩家 → 进入 CLAIMING 状态
    /// 如无 → 直接 NextTurn()
    void CheckClaims(int tile, int discarderIdx);

    /// 裁决所有响应，选出最高优先级的动作执行
    /// 优先级：胡(10) > 杠(3) > 碰(2) > 吃(1) > 过(0)
    /// 所有人都 PASS → NextTurn()
    void ResolveClaims();

    /// 执行副露/胡牌动作
    /// @param playerIdx  执行动作的玩家
    /// @param action     动作类型
    /// @param chiChoice  吃牌组合（仅 CHI 有效）
    /// 内部处理：移除手牌、添加副露、杠后摸牌、胡牌结算等
    void ExecuteAction(int playerIdx, Action::Enum action,
                       const ChiOption& chiChoice);

    /// 切换到下一位玩家的回合
    /// 流程：切换 currentPlayer → 摸牌 → 通知 EVT_TURN_START
    /// 牌墙为空时调用 SettleDrawGame() 流局
    void NextTurn();

    /// 胡牌结算
    /// @param winnerIdx  赢家索引
    /// @param winTile    胡的那张牌
    /// @param isZiMo     是否自摸
    /// 流程：计算番型 → 计算分数变化 → 应用到玩家 → 通知 EVT_PLAYER_WIN
    void SettleWin(int winnerIdx, int winTile, bool isZiMo);

    /// 流局结算
    /// 牌墙摸完无人胡牌时调用，无分数变化
    void SettleDrawGame();

    // ========================================================================
    // 禁止拷贝
    // ========================================================================
    MahjongRoom(const MahjongRoom&);
    MahjongRoom& operator=(const MahjongRoom&);
};

#endif // MAHJONG_ROOM_H
