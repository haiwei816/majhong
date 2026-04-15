// ============================================================================
// MahjongRoom.cpp - 房间状态机实现
// ============================================================================
//
// 实现 MahjongRoom.h 中声明的全部方法。
//
// 主要流程：
//   StartRound → [PLAYER_TURN] → OnDiscard → CheckClaims
//     → [CLAIMING] → OnDeclareAction → ResolveClaims → ExecuteAction
//     → NextTurn → [PLAYER_TURN] → ...
//     → SettleWin / SettleDrawGame → [ROUND_END]
//
// C++98 严格模式, 允许使用 STL 容器
//
// ============================================================================

#include "MahjongRoom.h"
#include <cstdlib>
#include <cstring>
#include <ctime>

// ============================================================================
// 构造 / 析构
// ============================================================================

MahjongRoom::MahjongRoom()
    : state_(GameState::WAITING)
    , playerCount_(MahjongConfig::PLAYER_COUNT)
    , currentPlayer_(0)
    , dealer_(0)
    , turnCount_(0)
    , discardTile_(0)
    , discardPlayer_(-1)
    , drawnTile_(0)
    , listener_(NULL)      // C++98: 使用 NULL 而非 nullptr
{
}

MahjongRoom::~MahjongRoom()
{
    // listener_ 是外部传入的观察者指针，由外部管理生命周期，不 delete
}

// ============================================================================
// 初始化
// ============================================================================

/// 初始化房间，分配座位和座风
/// 座风分配规则：playerIdx 0=东, 1=南, 2=西, 3=北
void MahjongRoom::Init(int playerCount, IGameEventListener* listener)
{
    playerCount_ = playerCount;
    listener_ = listener;

    for (int i = 0; i < playerCount_; ++i)
    {
        players_[i].Reset();
        players_[i].playerIdx = i;
        players_[i].wind = i + 1;  // 座风: 1=东, 2=南, 3=西, 4=北
    }
}

/// 设置玩家身份信息
/// 通常在 SessionServer 匹配成功后，由 GameServerHandler::OnCreateRoom 调用
void MahjongRoom::SetPlayerInfo(int idx, int userId, bool isHuman)
{
    if (idx < 0 || idx >= playerCount_) return;  // 越界保护
    players_[idx].userId = userId;
    players_[idx].isHuman = isHuman;
}

// ============================================================================
// 事件通知（观察者模式）
// ============================================================================

/// 将游戏事件广播给外部系统
/// listener_ 通常由 GameServerHandler 实现，负责将事件序列化发送给客户端
void MahjongRoom::Notify(const GameEventData& evt)
{
    if (listener_)
    {
        listener_->OnGameEvent(evt);
    }
}

// ============================================================================
// 开局
// ============================================================================

/// 开始一局新游戏
/// 完整流程：
///   1. 创建 136 张牌 → 洗牌
///   2. 重置所有玩家的单局数据
///   3. 每人发 13 张 → 排序手牌
///   4. 庄家摸第 14 张（庄家先行）
///   5. 状态切换到 PLAYER_TURN
///   6. 广播 EVT_GAME_START 和 EVT_TURN_START 事件
void MahjongRoom::StartRound()
{
    // --- 创建并洗牌 ---
    wall_ = TileWall::Create();             // 生成 136 张有序牌
    srand((unsigned int)time(NULL));        // 用当前时间作随机种子
    TileWall::Shuffle(wall_);               // Fisher-Yates 洗牌

    // --- 重置回合状态 ---
    state_ = GameState::DEALING;
    turnCount_ = 0;
    discardTile_ = 0;
    discardPlayer_ = -1;
    drawnTile_ = 0;

    // --- 清空玩家单局数据（保留身份和累计积分） ---
    for (int i = 0; i < playerCount_; ++i)
    {
        players_[i].ResetRound();
    }

    // --- 发牌：每人 13 张 ---
    // 模拟真实发牌顺序：轮流各发一张 × 13 轮
    for (int round = 0; round < MahjongConfig::HAND_SIZE; ++round)
    {
        for (int i = 0; i < playerCount_; ++i)
        {
            int tile = TileWall::Draw(wall_);
            if (tile >= 0)
            {
                players_[i].AddTile(tile);
            }
        }
    }

    // --- 排序所有玩家手牌 ---
    for (int i = 0; i < playerCount_; ++i)
    {
        players_[i].SortHand();
    }

    // --- 庄家摸第 14 张（庄家先行权） ---
    currentPlayer_ = dealer_;
    int tile = TileWall::Draw(wall_);
    if (tile >= 0)
    {
        players_[currentPlayer_].AddTile(tile);
        drawnTile_ = tile;
    }

    state_ = GameState::PLAYER_TURN;

    // --- 通知开局 ---
    {
        GameEventData evt;
        evt.type = GameEventData::EVT_GAME_START;
        evt.dealer = dealer_;
        evt.wallRemaining = (int)wall_.size();
        Notify(evt);
    }

    // --- 通知庄家回合开始 ---
    {
        GameEventData evt;
        evt.type = GameEventData::EVT_TURN_START;
        evt.playerIdx = currentPlayer_;
        evt.drawnTile = drawnTile_;
        Notify(evt);
    }
}

// ============================================================================
// 玩家出牌
// ============================================================================

/// 处理玩家出牌请求
/// 验证 → 移除手牌 → 记录弃牌 → 通知 → 检查响应
bool MahjongRoom::OnDiscard(int playerIdx, int tileCode)
{
    // --- 状态验证 ---
    if (state_ != GameState::PLAYER_TURN) return false;  // 不在玩家回合
    if (playerIdx != currentPlayer_) return false;        // 不是当前玩家

    MahjongPlayer& player = players_[playerIdx];

    // --- 从手牌移除 ---
    if (!player.RemoveTile(tileCode))
    {
        return false;  // 手牌中没有这张牌（非法操作）
    }

    player.SortHand();
    player.AddDiscard(tileCode);  // 记录到弃牌区（牌河）
    drawnTile_ = 0;                // 出牌后清除摸牌标记

    // --- 通知出牌事件 ---
    {
        GameEventData evt;
        evt.type = GameEventData::EVT_TILE_DISCARDED;
        evt.playerIdx = playerIdx;
        evt.tile = tileCode;
        Notify(evt);
    }

    // --- 检查其他玩家是否能吃碰杠胡 ---
    CheckClaims(tileCode, playerIdx);

    return true;
}

// ============================================================================
// 吃碰杠胡 响应检查
// ============================================================================

/// 检查除出牌者外的所有玩家，是否能对打出的牌进行操作
/// 检测顺序：胡 → 明杠 → 碰 → 吃（仅下家）
/// 有任何玩家有可操作项 → 进入 CLAIMING 状态等待响应
/// 无人可操作 → 直接 NextTurn()
void MahjongRoom::CheckClaims(int tile, int discarderIdx)
{
    // 清空上一轮的响应数据
    hasPendingClaim_.clear();
    claimResponses_.clear();
    pendingActions_.clear();

    discardTile_ = tile;
    discardPlayer_ = discarderIdx;

    bool hasClaim = false;

    for (int i = 0; i < playerCount_; ++i)
    {
        if (i == discarderIdx) continue;  // 跳过出牌者自己

        MahjongPlayer& player = players_[i];
        std::vector<ActionInfo> actions;

        // --- 检测胡（最高优先级） ---
        {
            std::vector<int> testHand(player.hand);
            testHand.push_back(tile);  // 假设加入这张牌
            if (WinCheck::CanWin(testHand))
            {
                ActionInfo act;
                act.action = Action::WIN;
                act.tile = tile;
                actions.push_back(act);
            }
        }

        // --- 检测明杠（手里有 3 张 + 打出 1 张 = 4 张） ---
        if (MeldCheck::CanMingKong(player.hand, tile))
        {
            ActionInfo act;
            act.action = Action::KONG;
            act.tile = tile;
            actions.push_back(act);
        }

        // --- 检测碰（手里有 2 张） ---
        if (MeldCheck::CanPong(player.hand, tile))
        {
            ActionInfo act;
            act.action = Action::PONG;
            act.tile = tile;
            actions.push_back(act);
        }

        // --- 检测吃（仅下家可吃，且仅数牌） ---
        int nextPlayer = (discarderIdx + 1) % playerCount_;
        if (i == nextPlayer)
        {
            std::vector<ChiOption> chiOpts = MeldCheck::CanChi(player.hand, tile);
            if (!chiOpts.empty())
            {
                ActionInfo act;
                act.action = Action::CHI;
                act.tile = tile;
                act.chiOptions = chiOpts;
                actions.push_back(act);
            }
        }

        // --- 记录待响应玩家 ---
        if (!actions.empty())
        {
            pendingActions_[i] = actions;    // 缓存可选动作（用于校验）
            hasPendingClaim_[i] = true;       // 标记需要响应
            hasClaim = true;
        }
    }

    if (hasClaim)
    {
        // 有人可操作 → 进入 CLAIMING 状态，等待所有待响应玩家提交选择
        state_ = GameState::CLAIMING;

        GameEventData evt;
        evt.type = GameEventData::EVT_CLAIM_AVAILABLE;
        evt.tile = tile;
        evt.playerIdx = discarderIdx;
        Notify(evt);
    }
    else
    {
        // 无人可操作 → 直接轮转到下一位玩家
        NextTurn();
    }
}

// ============================================================================
// 玩家提交响应
// ============================================================================

/// 收集玩家的吃碰杠胡/过 选择
/// 当所有待响应玩家都已提交后，自动调用 ResolveClaims 裁决
bool MahjongRoom::OnDeclareAction(int playerIdx, Action::Enum action,
                                  const ChiOption& chiChoice)
{
    // --- 状态验证 ---
    if (state_ != GameState::CLAIMING) return false;

    // 验证该玩家确实在待响应列表中
    if (hasPendingClaim_.find(playerIdx) == hasPendingClaim_.end()
        || !hasPendingClaim_[playerIdx])
    {
        return false;
    }

    // --- 记录响应 ---
    ClaimResponse resp;
    resp.playerIdx = playerIdx;
    resp.action = action;
    resp.chiChoice = chiChoice;
    resp.hasResponse = true;
    claimResponses_[playerIdx] = resp;

    // --- 检查是否所有待响应玩家都已提交 ---
    bool allResponded = true;
    for (std::map<int, bool>::const_iterator it = hasPendingClaim_.begin();
         it != hasPendingClaim_.end(); ++it)
    {
        if (it->second)  // 需要响应的玩家
        {
            if (claimResponses_.find(it->first) == claimResponses_.end()
                || !claimResponses_[it->first].hasResponse)
            {
                allResponded = false;
                break;
            }
        }
    }

    // --- 全部响应完毕 → 裁决 ---
    if (allResponded)
    {
        ResolveClaims();
    }

    return true;
}

// ============================================================================
// 裁决响应优先级
// ============================================================================

/// 从所有收集到的响应中选出优先级最高的动作执行
/// 优先级：胡(10) > 杠(3) > 碰(2) > 吃(1) > 过(0)
/// 同优先级时取先响应的玩家（实际上同优先级极少出现）
/// 全部 PASS → NextTurn()
void MahjongRoom::ResolveClaims()
{
    int bestPlayer = -1;
    Action::Enum bestAction = Action::PASS;
    int bestPriority = -1;
    ChiOption bestChi;

    // 遍历所有响应，找最高优先级
    for (std::map<int, ClaimResponse>::const_iterator it = claimResponses_.begin();
         it != claimResponses_.end(); ++it)
    {
        if (!it->second.hasResponse) continue;

        Action::Enum act = it->second.action;
        int priority = GetActionPriority(act);  // 查优先级表
        if (priority > bestPriority)
        {
            bestPriority = priority;
            bestAction = act;
            bestPlayer = it->first;
            bestChi = it->second.chiChoice;
        }
    }

    // 全部 PASS 或无有效响应 → 轮转
    if (bestAction == Action::PASS || bestPlayer < 0)
    {
        NextTurn();
        return;
    }

    // 执行获胜的动作
    ExecuteAction(bestPlayer, bestAction, bestChi);
}

// ============================================================================
// 执行副露 / 胡牌动作
// ============================================================================

/// 根据裁决结果执行具体动作
/// 各动作的处理逻辑：
///   WIN:  加入手牌 → 结算
///   KONG: 移除 3 张 → 添加明杠副露 → 杠后摸牌 → 新回合
///   PONG: 移除 2 张 → 添加碰副露 → 进入该玩家回合（不摸牌）
///   CHI:  移除吃组合中非 tile 的 2 张 → 添加吃副露 → 进入该玩家回合（不摸牌）
void MahjongRoom::ExecuteAction(int playerIdx, Action::Enum action,
                                const ChiOption& chiChoice)
{
    MahjongPlayer& player = players_[playerIdx];
    int tile = discardTile_;

    // ====== 胡牌 ======
    if (action == Action::WIN)
    {
        player.AddTile(tile);                   // 胡的牌加入手牌
        SettleWin(playerIdx, tile, false);       // 放铳结算（isZiMo=false）
        return;  // 胡牌后不需要通知回合开始
    }

    // ====== 明杠 ======
    else if (action == Action::KONG)
    {
        // 从手牌移除 3 张（第 4 张来自打出的牌）
        for (int k = 0; k < 3; ++k)
        {
            player.RemoveTile(tile);
        }

        // 创建明杠副露
        Meld meld;
        meld.type = MeldType::MING_KONG;
        meld.tiles.push_back(tile);
        meld.tiles.push_back(tile);
        meld.tiles.push_back(tile);
        meld.tiles.push_back(tile);
        meld.fromPlayer = discardPlayer_;
        player.AddMeld(meld);

        // 杠后摸牌（杠的特权：额外摸一张）
        player.SortHand();
        int drawn = TileWall::Draw(wall_);
        if (drawn >= 0)
        {
            player.AddTile(drawn);
            drawnTile_ = drawn;
        }
        else
        {
            drawnTile_ = 0;  // 牌墙已空
        }

        currentPlayer_ = playerIdx;
        state_ = GameState::PLAYER_TURN;

        {
            GameEventData evt;
            evt.type = GameEventData::EVT_ACTION_EXECUTED;
            evt.playerIdx = playerIdx;
            evt.tile = tile;
            evt.drawnTile = drawnTile_;
            Notify(evt);
        }
    }

    // ====== 碰 ======
    else if (action == Action::PONG)
    {
        // 从手牌移除 2 张（第 3 张来自打出的牌）
        player.RemoveTile(tile);
        player.RemoveTile(tile);

        // 创建碰副露
        Meld meld;
        meld.type = MeldType::PONG;
        meld.tiles.push_back(tile);
        meld.tiles.push_back(tile);
        meld.tiles.push_back(tile);
        meld.fromPlayer = discardPlayer_;
        player.AddMeld(meld);

        // 碰后不摸牌，直接进入该玩家回合
        player.SortHand();
        currentPlayer_ = playerIdx;
        state_ = GameState::PLAYER_TURN;
        drawnTile_ = 0;  // 碰后无新摸牌

        {
            GameEventData evt;
            evt.type = GameEventData::EVT_ACTION_EXECUTED;
            evt.playerIdx = playerIdx;
            evt.tile = tile;
            Notify(evt);
        }
    }

    // ====== 吃 ======
    else if (action == Action::CHI)
    {
        // 从手牌移除吃组合中非 tile 的 2 张
        // 例：tile=102, chiChoice={101,102,103} → 移除 101 和 103
        for (int i = 0; i < 3; ++i)
        {
            if (chiChoice.tiles[i] != tile)
            {
                player.RemoveTile(chiChoice.tiles[i]);
            }
        }

        // 创建吃副露
        Meld meld;
        meld.type = MeldType::CHI;
        meld.tiles.push_back(chiChoice.tiles[0]);
        meld.tiles.push_back(chiChoice.tiles[1]);
        meld.tiles.push_back(chiChoice.tiles[2]);
        meld.fromPlayer = discardPlayer_;
        player.AddMeld(meld);

        // 吃后不摸牌，直接进入该玩家回合
        player.SortHand();
        currentPlayer_ = playerIdx;
        state_ = GameState::PLAYER_TURN;
        drawnTile_ = 0;  // 吃后无新摸牌

        {
            GameEventData evt;
            evt.type = GameEventData::EVT_ACTION_EXECUTED;
            evt.playerIdx = playerIdx;
            evt.tile = tile;
            Notify(evt);
        }
    }

    // --- 通知回合开始（除胡牌外） ---
    {
        GameEventData evt;
        evt.type = GameEventData::EVT_TURN_START;
        evt.playerIdx = currentPlayer_;
        evt.drawnTile = drawnTile_;
        Notify(evt);
    }
}

// ============================================================================
// 自摸 / 暗杠 / 加杠
// ============================================================================

/// 玩家宣布自摸
/// 前置条件：当前回合 + 手牌能胡
bool MahjongRoom::OnZiMo(int playerIdx)
{
    if (state_ != GameState::PLAYER_TURN) return false;
    if (playerIdx != currentPlayer_) return false;

    MahjongPlayer& player = players_[playerIdx];
    if (!WinCheck::CanWin(player.hand)) return false;  // 手牌不能胡

    SettleWin(playerIdx, drawnTile_, true);  // 自摸结算（isZiMo=true）
    return true;
}

/// 玩家暗杠（手中 4 张同牌，自行开杠）
/// 杠后额外摸一张牌
bool MahjongRoom::OnAnKong(int playerIdx, int tileCode)
{
    if (state_ != GameState::PLAYER_TURN) return false;
    if (playerIdx != currentPlayer_) return false;

    MahjongPlayer& player = players_[playerIdx];

    // 验证手中确实有 4 张
    std::map<int, int> counts = TileWall::CountTiles(player.hand);
    if (counts[tileCode] < 4) return false;

    // 移除 4 张
    for (int k = 0; k < 4; ++k)
    {
        player.RemoveTile(tileCode);
    }

    // 创建暗杠副露（fromPlayer = -1 表示暗杠/自己）
    Meld meld;
    meld.type = MeldType::AN_KONG;
    meld.tiles.push_back(tileCode);
    meld.tiles.push_back(tileCode);
    meld.tiles.push_back(tileCode);
    meld.tiles.push_back(tileCode);
    meld.fromPlayer = -1;
    player.AddMeld(meld);

    // 杠后摸牌
    player.SortHand();
    int drawn = TileWall::Draw(wall_);
    if (drawn >= 0)
    {
        player.AddTile(drawn);
        drawnTile_ = drawn;
    }
    else
    {
        drawnTile_ = 0;
    }

    // 通知暗杠动作
    {
        GameEventData evt;
        evt.type = GameEventData::EVT_ACTION_EXECUTED;
        evt.playerIdx = playerIdx;
        evt.tile = tileCode;
        evt.drawnTile = drawnTile_;
        Notify(evt);
    }
    // 通知回合继续（暗杠后仍是当前玩家的回合）
    {
        GameEventData evt;
        evt.type = GameEventData::EVT_TURN_START;
        evt.playerIdx = currentPlayer_;
        evt.drawnTile = drawnTile_;
        Notify(evt);
    }

    return true;
}

/// 玩家加杠（将已碰的 3 张升级为 4 张杠）
/// 杠后额外摸一张牌
bool MahjongRoom::OnJiaKong(int playerIdx, int tileCode)
{
    if (state_ != GameState::PLAYER_TURN) return false;
    if (playerIdx != currentPlayer_) return false;

    MahjongPlayer& player = players_[playerIdx];

    // 验证手牌有这张牌
    std::map<int, int> counts = TileWall::CountTiles(player.hand);
    if (counts[tileCode] < 1) return false;

    // 将碰升级为加杠（在 melds 中修改）
    if (!player.UpgradePongToKong(tileCode)) return false;
    player.RemoveTile(tileCode);  // 从手牌移除第 4 张

    // 杠后摸牌
    player.SortHand();
    int drawn = TileWall::Draw(wall_);
    if (drawn >= 0)
    {
        player.AddTile(drawn);
        drawnTile_ = drawn;
    }
    else
    {
        drawnTile_ = 0;
    }

    // 通知加杠动作
    {
        GameEventData evt;
        evt.type = GameEventData::EVT_ACTION_EXECUTED;
        evt.playerIdx = playerIdx;
        evt.tile = tileCode;
        evt.drawnTile = drawnTile_;
        Notify(evt);
    }
    // 通知回合继续
    {
        GameEventData evt;
        evt.type = GameEventData::EVT_TURN_START;
        evt.playerIdx = currentPlayer_;
        evt.drawnTile = drawnTile_;
        Notify(evt);
    }

    return true;
}

// ============================================================================
// 回合切换
// ============================================================================

/// 切换到下一位玩家的回合
/// 顺序：0 → 1 → 2 → 3 → 0（逆时针）
/// 牌墙为空时触发流局
void MahjongRoom::NextTurn()
{
    currentPlayer_ = (currentPlayer_ + 1) % playerCount_;
    discardTile_ = 0;
    discardPlayer_ = -1;
    ++turnCount_;

    // 从牌墙摸牌
    int tile = TileWall::Draw(wall_);
    if (tile < 0)
    {
        // 牌墙已空 → 流局
        SettleDrawGame();
        return;
    }

    MahjongPlayer& player = players_[currentPlayer_];
    player.SortHand();
    player.AddTile(tile);
    drawnTile_ = tile;

    state_ = GameState::PLAYER_TURN;

    // 通知回合开始
    GameEventData evt;
    evt.type = GameEventData::EVT_TURN_START;
    evt.playerIdx = currentPlayer_;
    evt.drawnTile = tile;
    Notify(evt);
}

// ============================================================================
// 结算
// ============================================================================

/// 胡牌结算
/// 流程：
///   1. 计算番型（CalcScore）
///   2. 根据自摸/放铳计算分数变化
///   3. 应用分数到玩家的 score 和 cumulativeScore
///   4. 广播 EVT_PLAYER_WIN 事件
void MahjongRoom::SettleWin(int winnerIdx, int winTile, bool isZiMo)
{
    state_ = GameState::ROUND_END;

    MahjongPlayer& winner = players_[winnerIdx];

    // --- 计算番型和总分 ---
    FanResult fanResult = FanCalc::CalcScore(winner.hand, winner.melds,
                                              winTile, isZiMo);

    // --- 计算分数变化 ---
    if (isZiMo)
    {
        // 自摸：三家均摊扣分
        lastSettlement_.CalcZiMoWin(winnerIdx, fanResult.totalScore, playerCount_);
    }
    else
    {
        // 放铳：放铳者一人扣分
        lastSettlement_.CalcDiscardWin(winnerIdx, discardPlayer_, fanResult.totalScore);
    }
    lastSettlement_.fanResult = fanResult;

    // --- 应用分数到玩家 ---
    for (int i = 0; i < playerCount_; ++i)
    {
        players_[i].score += lastSettlement_.deltas[i];
        players_[i].cumulativeScore += lastSettlement_.deltas[i];
    }

    // --- 广播胡牌事件 ---
    {
        GameEventData evt;
        evt.type = GameEventData::EVT_PLAYER_WIN;
        evt.playerIdx = winnerIdx;
        evt.tile = winTile;
        evt.isZiMo = isZiMo;
        evt.fanResult = fanResult;
        for (int i = 0; i < playerCount_; ++i)
        {
            evt.scoreDeltas[i] = lastSettlement_.deltas[i];
        }
        Notify(evt);
    }
}

/// 流局结算
/// 牌墙摸完仍无人胡牌，无分数变化
void MahjongRoom::SettleDrawGame()
{
    state_ = GameState::ROUND_END;
    lastSettlement_.CalcDrawGame();

    GameEventData evt;
    evt.type = GameEventData::EVT_DRAW_GAME;
    Notify(evt);
}

// ============================================================================
// 查询: 获取可用操作（摸牌后）
// ============================================================================

/// 获取当前玩家摸牌后可以执行的特殊操作
/// 检测项：自摸 → 暗杠 → 加杠
/// 如果无特殊操作，玩家只能出牌
std::vector<ActionInfo> MahjongRoom::GetAvailableActions(int playerIdx)
{
    std::vector<ActionInfo> result;

    // 仅在玩家回合且是当前玩家时有效
    if (state_ != GameState::PLAYER_TURN) return result;
    if (playerIdx != currentPlayer_) return result;

    MahjongPlayer& player = players_[playerIdx];

    // --- 自摸检测 ---
    if (WinCheck::CanWin(player.hand))
    {
        ActionInfo act;
        act.action = Action::WIN;
        act.tile = drawnTile_;
        result.push_back(act);
    }

    // --- 暗杠检测（可能有多种暗杠选择） ---
    {
        std::vector<int> anKongs = MeldCheck::CanAnKong(player.hand);
        for (size_t k = 0; k < anKongs.size(); ++k)
        {
            ActionInfo act;
            act.action = Action::AN_KONG;
            act.tile = anKongs[k];
            result.push_back(act);
        }
    }

    // --- 加杠检测（碰后再摸到同牌） ---
    {
        std::vector<int> jiaKongs = MeldCheck::CanJiaKong(player.hand, player.melds);
        for (size_t k = 0; k < jiaKongs.size(); ++k)
        {
            ActionInfo act;
            act.action = Action::JIA_KONG;
            act.tile = jiaKongs[k];
            result.push_back(act);
        }
    }

    return result;
}
