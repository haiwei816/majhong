// ============================================================================
// MahjongRoom.h - 房间对象：状态机、回合管理、服务器权威逻辑
// ============================================================================
// 对应 Lua 端 GameLogic.lua 的完整移植
// C++98 严格模式, 允许使用 STL 容器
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
// 房间对象
// ============================================================================
class MahjongRoom {
public:
    // --- 构造/析构 ---
    MahjongRoom();
    ~MahjongRoom();

    // --- 初始化 ---
    void Init(int playerCount, IGameEventListener* listener);

    // 设置玩家信息
    void SetPlayerInfo(int idx, int userId, bool isHuman);

    // --- 开局 ---
    void StartRound();

    // --- 玩家操作（GameServer 调用入口） ---

    // 玩家出牌
    bool OnDiscard(int playerIdx, int tileCode);

    // 玩家提交吃碰杠胡/过 响应
    bool OnDeclareAction(int playerIdx, Action::Enum action,
                         const ChiOption& chiChoice);

    // 玩家宣布自摸
    bool OnZiMo(int playerIdx);

    // 玩家暗杠
    bool OnAnKong(int playerIdx, int tileCode);

    // 玩家加杠
    bool OnJiaKong(int playerIdx, int tileCode);

    // --- 查询接口 ---

    // 获取玩家的可用操作列表（摸牌后）
    std::vector<ActionInfo> GetAvailableActions(int playerIdx);

    // 获取剩余牌墙数
    int GetWallRemaining() const { return (int)wall_.size(); }

    // 获取当前状态
    GameState::Enum GetState() const { return state_; }

    // 获取当前回合玩家
    int GetCurrentPlayer() const { return currentPlayer_; }

    // 获取玩家数据（只读）
    const MahjongPlayer& GetPlayer(int idx) const { return players_[idx]; }

    // 获取庄家
    int GetDealer() const { return dealer_; }

    // 获取上一次结算信息
    const ScoreSettlement& GetLastSettlement() const { return lastSettlement_; }

    // --- 内部辅助（公开供 AI 调用）---

    // 获取当前被打出等待响应的牌
    int GetDiscardTile() const { return discardTile_; }

    // 获取打出牌的玩家索引
    int GetDiscardPlayer() const { return discardPlayer_; }

    // 获取玩家当前摸到的牌
    int GetDrawnTile() const { return drawnTile_; }

private:
    // --- 状态 ---
    GameState::Enum state_;
    int     playerCount_;
    int     currentPlayer_;         // 当前回合玩家 (0-based)
    int     dealer_;                // 庄家 (0-based)
    int     turnCount_;             // 回合计数

    // --- 牌墙 ---
    std::vector<int> wall_;

    // --- 玩家 ---
    MahjongPlayer players_[MahjongConfig::PLAYER_COUNT];

    // --- 打出牌 & 响应收集 ---
    int     discardTile_;           // 当前被打出的牌
    int     discardPlayer_;         // 打出牌的玩家
    int     drawnTile_;             // 当前玩家刚摸到的牌

    // Claim 相关
    std::map<int, bool>             hasPendingClaim_;    // playerIdx → 是否有待响应
    std::map<int, ClaimResponse>    claimResponses_;     // playerIdx → 已收到的响应
    // 每个玩家的可选动作（缓存, 用于验证）
    std::map<int, std::vector<ActionInfo> > pendingActions_;

    // --- 结算 ---
    ScoreSettlement lastSettlement_;

    // --- 事件回调 ---
    IGameEventListener* listener_;

    // --- 内部方法 ---
    void Notify(const GameEventData& evt);
    void CheckClaims(int tile, int discarderIdx);
    void ResolveClaims();
    void ExecuteAction(int playerIdx, Action::Enum action,
                       const ChiOption& chiChoice);
    void NextTurn();
    void SettleWin(int winnerIdx, int winTile, bool isZiMo);
    void SettleDrawGame();

    // 禁止拷贝
    MahjongRoom(const MahjongRoom&);
    MahjongRoom& operator=(const MahjongRoom&);
};

#endif // MAHJONG_ROOM_H
