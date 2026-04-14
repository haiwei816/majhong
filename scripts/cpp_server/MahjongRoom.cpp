// ============================================================================
// MahjongRoom.cpp - 房间状态机实现
// ============================================================================
// C++98 严格模式, 允许使用 STL 容器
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
    , listener_(NULL)
{
}

MahjongRoom::~MahjongRoom()
{
    // listener_ 由外部管理, 不 delete
}

// ============================================================================
// 初始化
// ============================================================================

void MahjongRoom::Init(int playerCount, IGameEventListener* listener)
{
    playerCount_ = playerCount;
    listener_ = listener;

    for (int i = 0; i < playerCount_; ++i)
    {
        players_[i].Reset();
        players_[i].playerIdx = i;
        players_[i].wind = i + 1;  // 1=东, 2=南, 3=西, 4=北
    }
}

void MahjongRoom::SetPlayerInfo(int idx, int userId, bool isHuman)
{
    if (idx < 0 || idx >= playerCount_) return;
    players_[idx].userId = userId;
    players_[idx].isHuman = isHuman;
}

// ============================================================================
// 事件通知
// ============================================================================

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

void MahjongRoom::StartRound()
{
    // 创建并洗牌
    wall_ = TileWall::Create();
    srand((unsigned int)time(NULL));
    TileWall::Shuffle(wall_);

    state_ = GameState::DEALING;
    turnCount_ = 0;
    discardTile_ = 0;
    discardPlayer_ = -1;
    drawnTile_ = 0;

    // 清空玩家一局数据
    for (int i = 0; i < playerCount_; ++i)
    {
        players_[i].ResetRound();
    }

    // 发牌：每人13张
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

    // 排序手牌
    for (int i = 0; i < playerCount_; ++i)
    {
        players_[i].SortHand();
    }

    // 庄家摸第14张
    currentPlayer_ = dealer_;
    int tile = TileWall::Draw(wall_);
    if (tile >= 0)
    {
        players_[currentPlayer_].AddTile(tile);
        drawnTile_ = tile;
    }

    state_ = GameState::PLAYER_TURN;

    // 通知开局
    {
        GameEventData evt;
        evt.type = GameEventData::EVT_GAME_START;
        evt.dealer = dealer_;
        evt.wallRemaining = (int)wall_.size();
        Notify(evt);
    }

    // 通知庄家回合开始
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

bool MahjongRoom::OnDiscard(int playerIdx, int tileCode)
{
    if (state_ != GameState::PLAYER_TURN) return false;
    if (playerIdx != currentPlayer_) return false;

    MahjongPlayer& player = players_[playerIdx];

    // 从手牌移除
    if (!player.RemoveTile(tileCode))
    {
        return false;
    }

    player.SortHand();
    player.AddDiscard(tileCode);
    drawnTile_ = 0;

    // 通知出牌
    {
        GameEventData evt;
        evt.type = GameEventData::EVT_TILE_DISCARDED;
        evt.playerIdx = playerIdx;
        evt.tile = tileCode;
        Notify(evt);
    }

    // 检查其他玩家是否能吃碰杠胡
    CheckClaims(tileCode, playerIdx);

    return true;
}

// ============================================================================
// 吃碰杠胡响应检查
// ============================================================================

void MahjongRoom::CheckClaims(int tile, int discarderIdx)
{
    hasPendingClaim_.clear();
    claimResponses_.clear();
    pendingActions_.clear();

    discardTile_ = tile;
    discardPlayer_ = discarderIdx;

    bool hasClaim = false;

    for (int i = 0; i < playerCount_; ++i)
    {
        if (i == discarderIdx) continue;

        MahjongPlayer& player = players_[i];
        std::vector<ActionInfo> actions;

        // 检测胡
        {
            std::vector<int> testHand(player.hand);
            testHand.push_back(tile);
            if (WinCheck::CanWin(testHand))
            {
                ActionInfo act;
                act.action = Action::WIN;
                act.tile = tile;
                actions.push_back(act);
            }
        }

        // 检测明杠
        if (MeldCheck::CanMingKong(player.hand, tile))
        {
            ActionInfo act;
            act.action = Action::KONG;
            act.tile = tile;
            actions.push_back(act);
        }

        // 检测碰
        if (MeldCheck::CanPong(player.hand, tile))
        {
            ActionInfo act;
            act.action = Action::PONG;
            act.tile = tile;
            actions.push_back(act);
        }

        // 检测吃（仅下家）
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

        if (!actions.empty())
        {
            pendingActions_[i] = actions;
            hasPendingClaim_[i] = true;
            hasClaim = true;
        }
    }

    if (hasClaim)
    {
        state_ = GameState::CLAIMING;

        GameEventData evt;
        evt.type = GameEventData::EVT_CLAIM_AVAILABLE;
        evt.tile = tile;
        evt.playerIdx = discarderIdx;
        Notify(evt);
    }
    else
    {
        NextTurn();
    }
}

// ============================================================================
// 玩家提交响应
// ============================================================================

bool MahjongRoom::OnDeclareAction(int playerIdx, Action::Enum action,
                                  const ChiOption& chiChoice)
{
    if (state_ != GameState::CLAIMING) return false;
    if (hasPendingClaim_.find(playerIdx) == hasPendingClaim_.end()
        || !hasPendingClaim_[playerIdx])
    {
        return false;
    }

    ClaimResponse resp;
    resp.playerIdx = playerIdx;
    resp.action = action;
    resp.chiChoice = chiChoice;
    resp.hasResponse = true;
    claimResponses_[playerIdx] = resp;

    // 检查是否所有待响应的玩家都已响应
    bool allResponded = true;
    for (std::map<int, bool>::const_iterator it = hasPendingClaim_.begin();
         it != hasPendingClaim_.end(); ++it)
    {
        if (it->second)
        {
            if (claimResponses_.find(it->first) == claimResponses_.end()
                || !claimResponses_[it->first].hasResponse)
            {
                allResponded = false;
                break;
            }
        }
    }

    if (allResponded)
    {
        ResolveClaims();
    }

    return true;
}

// ============================================================================
// 裁决响应优先级
// ============================================================================

void MahjongRoom::ResolveClaims()
{
    int bestPlayer = -1;
    Action::Enum bestAction = Action::PASS;
    int bestPriority = -1;
    ChiOption bestChi;

    for (std::map<int, ClaimResponse>::const_iterator it = claimResponses_.begin();
         it != claimResponses_.end(); ++it)
    {
        if (!it->second.hasResponse) continue;

        Action::Enum act = it->second.action;
        int priority = GetActionPriority(act);
        if (priority > bestPriority)
        {
            bestPriority = priority;
            bestAction = act;
            bestPlayer = it->first;
            bestChi = it->second.chiChoice;
        }
    }

    if (bestAction == Action::PASS || bestPlayer < 0)
    {
        NextTurn();
        return;
    }

    ExecuteAction(bestPlayer, bestAction, bestChi);
}

// ============================================================================
// 执行吃碰杠胡动作
// ============================================================================

void MahjongRoom::ExecuteAction(int playerIdx, Action::Enum action,
                                const ChiOption& chiChoice)
{
    MahjongPlayer& player = players_[playerIdx];
    int tile = discardTile_;

    if (action == Action::WIN)
    {
        // 胡牌
        player.AddTile(tile);
        SettleWin(playerIdx, tile, false);
        return;     // 胡牌后不需要通知回合开始
    }
    else if (action == Action::KONG)
    {
        // 明杠: 从手牌移除3张
        for (int k = 0; k < 3; ++k)
        {
            player.RemoveTile(tile);
        }
        Meld meld;
        meld.type = MeldType::MING_KONG;
        meld.tiles.push_back(tile);
        meld.tiles.push_back(tile);
        meld.tiles.push_back(tile);
        meld.tiles.push_back(tile);
        meld.fromPlayer = discardPlayer_;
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
    else if (action == Action::PONG)
    {
        // 碰: 从手牌移除2张
        player.RemoveTile(tile);
        player.RemoveTile(tile);

        Meld meld;
        meld.type = MeldType::PONG;
        meld.tiles.push_back(tile);
        meld.tiles.push_back(tile);
        meld.tiles.push_back(tile);
        meld.fromPlayer = discardPlayer_;
        player.AddMeld(meld);

        player.SortHand();
        currentPlayer_ = playerIdx;
        state_ = GameState::PLAYER_TURN;
        drawnTile_ = 0;

        {
            GameEventData evt;
            evt.type = GameEventData::EVT_ACTION_EXECUTED;
            evt.playerIdx = playerIdx;
            evt.tile = tile;
            Notify(evt);
        }
    }
    else if (action == Action::CHI)
    {
        // 吃: 从手牌移除组合中非 tile 的2张
        for (int i = 0; i < 3; ++i)
        {
            if (chiChoice.tiles[i] != tile)
            {
                player.RemoveTile(chiChoice.tiles[i]);
            }
        }
        Meld meld;
        meld.type = MeldType::CHI;
        meld.tiles.push_back(chiChoice.tiles[0]);
        meld.tiles.push_back(chiChoice.tiles[1]);
        meld.tiles.push_back(chiChoice.tiles[2]);
        meld.fromPlayer = discardPlayer_;
        player.AddMeld(meld);

        player.SortHand();
        currentPlayer_ = playerIdx;
        state_ = GameState::PLAYER_TURN;
        drawnTile_ = 0;

        {
            GameEventData evt;
            evt.type = GameEventData::EVT_ACTION_EXECUTED;
            evt.playerIdx = playerIdx;
            evt.tile = tile;
            Notify(evt);
        }
    }

    // 通知回合开始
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

bool MahjongRoom::OnZiMo(int playerIdx)
{
    if (state_ != GameState::PLAYER_TURN) return false;
    if (playerIdx != currentPlayer_) return false;

    MahjongPlayer& player = players_[playerIdx];
    if (!WinCheck::CanWin(player.hand)) return false;

    SettleWin(playerIdx, drawnTile_, true);
    return true;
}

bool MahjongRoom::OnAnKong(int playerIdx, int tileCode)
{
    if (state_ != GameState::PLAYER_TURN) return false;
    if (playerIdx != currentPlayer_) return false;

    MahjongPlayer& player = players_[playerIdx];
    std::map<int, int> counts = TileWall::CountTiles(player.hand);
    if (counts[tileCode] < 4) return false;

    // 移除4张
    for (int k = 0; k < 4; ++k)
    {
        player.RemoveTile(tileCode);
    }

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

    {
        GameEventData evt;
        evt.type = GameEventData::EVT_ACTION_EXECUTED;
        evt.playerIdx = playerIdx;
        evt.tile = tileCode;
        evt.drawnTile = drawnTile_;
        Notify(evt);
    }
    {
        GameEventData evt;
        evt.type = GameEventData::EVT_TURN_START;
        evt.playerIdx = currentPlayer_;
        evt.drawnTile = drawnTile_;
        Notify(evt);
    }

    return true;
}

bool MahjongRoom::OnJiaKong(int playerIdx, int tileCode)
{
    if (state_ != GameState::PLAYER_TURN) return false;
    if (playerIdx != currentPlayer_) return false;

    MahjongPlayer& player = players_[playerIdx];

    // 确认手牌有这张, 且已有对应碰
    std::map<int, int> counts = TileWall::CountTiles(player.hand);
    if (counts[tileCode] < 1) return false;

    if (!player.UpgradePongToKong(tileCode)) return false;
    player.RemoveTile(tileCode);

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

    {
        GameEventData evt;
        evt.type = GameEventData::EVT_ACTION_EXECUTED;
        evt.playerIdx = playerIdx;
        evt.tile = tileCode;
        evt.drawnTile = drawnTile_;
        Notify(evt);
    }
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

void MahjongRoom::NextTurn()
{
    currentPlayer_ = (currentPlayer_ + 1) % playerCount_;
    discardTile_ = 0;
    discardPlayer_ = -1;
    ++turnCount_;

    // 摸牌
    int tile = TileWall::Draw(wall_);
    if (tile < 0)
    {
        SettleDrawGame();
        return;
    }

    MahjongPlayer& player = players_[currentPlayer_];
    player.SortHand();
    player.AddTile(tile);
    drawnTile_ = tile;

    state_ = GameState::PLAYER_TURN;

    GameEventData evt;
    evt.type = GameEventData::EVT_TURN_START;
    evt.playerIdx = currentPlayer_;
    evt.drawnTile = tile;
    Notify(evt);
}

// ============================================================================
// 结算
// ============================================================================

void MahjongRoom::SettleWin(int winnerIdx, int winTile, bool isZiMo)
{
    state_ = GameState::ROUND_END;

    MahjongPlayer& winner = players_[winnerIdx];
    FanResult fanResult = FanCalc::CalcScore(winner.hand, winner.melds,
                                              winTile, isZiMo);

    // 计算分数变化
    if (isZiMo)
    {
        lastSettlement_.CalcZiMoWin(winnerIdx, fanResult.totalScore, playerCount_);
    }
    else
    {
        lastSettlement_.CalcDiscardWin(winnerIdx, discardPlayer_, fanResult.totalScore);
    }
    lastSettlement_.fanResult = fanResult;

    // 应用分数
    for (int i = 0; i < playerCount_; ++i)
    {
        players_[i].score += lastSettlement_.deltas[i];
        players_[i].cumulativeScore += lastSettlement_.deltas[i];
    }

    // 通知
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

std::vector<ActionInfo> MahjongRoom::GetAvailableActions(int playerIdx)
{
    std::vector<ActionInfo> result;

    if (state_ != GameState::PLAYER_TURN) return result;
    if (playerIdx != currentPlayer_) return result;

    MahjongPlayer& player = players_[playerIdx];

    // 自摸检测
    if (WinCheck::CanWin(player.hand))
    {
        ActionInfo act;
        act.action = Action::WIN;
        act.tile = drawnTile_;
        result.push_back(act);
    }

    // 暗杠检测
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

    // 加杠检测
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
