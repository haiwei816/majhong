// ============================================================================
// Mahjong.cpp - 麻将游戏服务端 · 合并实现文件
// ============================================================================
//
// 本文件将原先拆分的 5 个实现文件合并为一个。
//
// 【合并来源】
//   1. MahjongLogic.cpp       → 核心算法实现
//   2. MahjongRoom.cpp        → 房间状态机实现
//   3. MahjongAI.cpp          → AI 策略实现
//   4. MahjongConfig.cpp      → XML 配置加载实现
//   5. GameServerHandler.cpp  → 请求处理器实现
//
// 【类型约定】
//   uint32  → 通用无符号 32 位（牌编码、索引、计数等）
//   int32   → 有符号 32 位（分数变化、可为负值的量）
//   uint64  → 无符号 64 位（userId, roomId 等）
//
// 【哨兵常量】
//   INVALID_INDEX = 0xFFFFFFFF → 无效索引（替代原先 -1）
//   INVALID_TILE  = 0          → 无效牌编码（0 不是合法牌）
//
// C++98 严格模式, 允许使用 STL 容器
//
// ============================================================================

#include "Mahjong.h"
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <cstdio>
#include <algorithm>

// ============================================================================
// MahjongConfig 静态常量定义
// ============================================================================
const float MahjongConfig::AI_THINK_MIN = 2.0f;
const float MahjongConfig::AI_THINK_MAX = 3.0f;


// ############################################################################
//
//  第一部分: MahjongLogic — 核心算法实现
//
// ############################################################################

// ============================================================================
// 全局番型数据表
// ============================================================================
const FanInfo FAN_TABLE[] = {
    /* PING_HU    (0) */ FanInfo("\xe5\xb9\xb3\xe8\x83\xa1",       1),  // 平胡
    /* ZI_MO      (1) */ FanInfo("\xe8\x87\xaa\xe6\x91\xb8",       1),  // 自摸
    /* PONG_PONG  (2) */ FanInfo("\xe7\xa2\xb0\xe7\xa2\xb0\xe8\x83\xa1", 2),  // 碰碰胡
    /* QING_YI_SE (3) */ FanInfo("\xe6\xb8\x85\xe4\xb8\x80\xe8\x89\xb2", 4),  // 清一色
    /* HUN_YI_SE  (4) */ FanInfo("\xe6\xb7\xb7\xe4\xb8\x80\xe8\x89\xb2", 2),  // 混一色
    /* QI_DUI     (5) */ FanInfo("\xe4\xb8\x83\xe5\xaf\xb9\xe5\xad\x90", 4),  // 七对子
    /* DA_SI_XI   (6) */ FanInfo("\xe5\xa4\xa7\xe5\x9b\x9b\xe5\x96\x9c", 8),  // 大四喜
    /* XIAO_SI_XI (7) */ FanInfo("\xe5\xb0\x8f\xe5\x9b\x9b\xe5\x96\x9c", 6),  // 小四喜
    /* ZI_YI_SE   (8) */ FanInfo("\xe5\xad\x97\xe4\xb8\x80\xe8\x89\xb2", 8),  // 字一色
    /* QING_LONG  (9) */ FanInfo("\xe4\xb8\x80\xe6\x9d\xa1\xe9\xbe\x99", 2)   // 一条龙
};

// ============================================================================
// TileWall — 牌墙操作
// ============================================================================

std::vector<uint32> TileWall::Create()
{
    std::vector<uint32> tiles;
    tiles.reserve(MahjongConfig::TOTAL_TILES);

    // 数牌：万(1)/条(2)/筒(3)，每种 1-9，每个 4 张
    for (uint32 suit = 1; suit <= 3; ++suit)
        for (uint32 value = 1; value <= 9; ++value)
            for (uint32 k = 0; k < 4; ++k)
                tiles.push_back(TileCode::Encode(suit, value));

    // 风牌：东(1)/南(2)/西(3)/北(4)
    for (uint32 value = 1; value <= 4; ++value)
        for (uint32 k = 0; k < 4; ++k)
            tiles.push_back(TileCode::Encode(MahjongSuit::FENG, value));

    // 箭牌：中(1)/发(2)/白(3)
    for (uint32 value = 1; value <= 3; ++value)
        for (uint32 k = 0; k < 4; ++k)
            tiles.push_back(TileCode::Encode(MahjongSuit::JIAN, value));

    return tiles;
}

void TileWall::Shuffle(std::vector<uint32>& tiles)
{
    int count = (int)tiles.size();
    for (int i = count - 1; i >= 1; --i)
    {
        int j = rand() % (i + 1);
        std::swap(tiles[i], tiles[j]);
    }
}

uint32 TileWall::Draw(std::vector<uint32>& wall)
{
    if (wall.empty()) return INVALID_TILE;  // 牌墙为空，返回无效牌
    uint32 tile = wall.back();
    wall.pop_back();
    return tile;
}

void TileWall::SortHand(std::vector<uint32>& hand)
{
    std::sort(hand.begin(), hand.end());
}

bool TileWall::RemoveFromHand(std::vector<uint32>& hand, uint32 tileCode)
{
    for (std::vector<uint32>::iterator it = hand.begin(); it != hand.end(); ++it)
    {
        if (*it == tileCode)
        {
            hand.erase(it);
            return true;
        }
    }
    return false;
}

std::map<uint32, uint32> TileWall::CountTiles(const std::vector<uint32>& hand)
{
    std::map<uint32, uint32> counts;
    for (size_t i = 0; i < hand.size(); ++i)
    {
        ++counts[hand[i]];
    }
    return counts;
}

// ============================================================================
// WinCheck — 胡牌检测
// ============================================================================

bool WinCheck::CanWin(const std::vector<uint32>& hand)
{
    uint32 handCount = (uint32)hand.size();
    if (handCount % 3 != 2) return false;

    std::map<uint32, uint32> counts = TileWall::CountTiles(hand);
    if (CheckStandardWin(counts)) return true;

    counts = TileWall::CountTiles(hand);
    return CheckSevenPairs(counts, handCount);
}

bool WinCheck::CheckStandardWin(std::map<uint32, uint32>& counts)
{
    std::vector<uint32> allKinds = TileCode::GetAllKinds();

    for (size_t k = 0; k < allKinds.size(); ++k)
    {
        uint32 code = allKinds[k];
        if (counts[code] >= 2)
        {
            counts[code] -= 2;
            bool ok = RemoveMelds(counts, allKinds, 0);
            counts[code] += 2;
            if (ok) return true;
        }
    }
    return false;
}

bool WinCheck::RemoveMelds(std::map<uint32, uint32>& counts,
                           const std::vector<uint32>& allKinds, uint32 startIdx)
{
    // 找第一个数量 > 0 的牌
    uint32 firstCode = INVALID_TILE;
    uint32 foundIdx = 0;
    for (uint32 k = startIdx; k < (uint32)allKinds.size(); ++k)
    {
        uint32 code = allKinds[k];
        if (counts[code] > 0)
        {
            firstCode = code;
            foundIdx = k;
            break;
        }
    }

    // 全部移除完毕
    if (firstCode == INVALID_TILE) return true;

    uint32 suit = TileCode::GetSuit(firstCode);
    uint32 value = TileCode::GetValue(firstCode);

    // --- 尝试刻子 ---
    if (counts[firstCode] >= 3)
    {
        counts[firstCode] -= 3;
        if (RemoveMelds(counts, allKinds, foundIdx))
        {
            counts[firstCode] += 3;
            return true;
        }
        counts[firstCode] += 3;
    }

    // --- 尝试顺子（仅数牌, value <= 7） ---
    if (TileCode::IsNumberTile(firstCode) && value <= 7)
    {
        uint32 c2 = TileCode::Encode(suit, value + 1);
        uint32 c3 = TileCode::Encode(suit, value + 2);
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
            counts[firstCode] += 1;
            counts[c2] += 1;
            counts[c3] += 1;
        }
    }

    return false;
}

bool WinCheck::CheckSevenPairs(const std::map<uint32, uint32>& counts, uint32 totalCount)
{
    if (totalCount != 14) return false;

    uint32 pairCount = 0;
    for (std::map<uint32, uint32>::const_iterator it = counts.begin();
         it != counts.end(); ++it)
    {
        uint32 cnt = it->second;
        if (cnt % 2 != 0) return false;
        pairCount += cnt / 2;
    }
    return pairCount == 7;
}

std::vector<uint32> WinCheck::GetListening(const std::vector<uint32>& hand)
{
    std::vector<uint32> result;
    std::vector<uint32> allKinds = TileCode::GetAllKinds();

    for (size_t k = 0; k < allKinds.size(); ++k)
    {
        uint32 code = allKinds[k];
        std::vector<uint32> testHand(hand);
        testHand.push_back(code);

        if (CanWin(testHand))
        {
            result.push_back(code);
        }
    }
    return result;
}

// ============================================================================
// MeldCheck — 吃碰杠判断
// ============================================================================

std::vector<ChiOption> MeldCheck::CanChi(const std::vector<uint32>& hand, uint32 tile)
{
    std::vector<ChiOption> options;
    if (!TileCode::IsNumberTile(tile)) return options;

    uint32 suit = TileCode::GetSuit(tile);
    uint32 value = TileCode::GetValue(tile);
    std::map<uint32, uint32> counts = TileWall::CountTiles(hand);

    // tile 作左端
    if (value <= 7)
    {
        uint32 c2 = TileCode::Encode(suit, value + 1);
        uint32 c3 = TileCode::Encode(suit, value + 2);
        if (counts[c2] > 0 && counts[c3] > 0)
            options.push_back(ChiOption(tile, c2, c3));
    }

    // tile 作中间
    if (value >= 2 && value <= 8)
    {
        uint32 c1 = TileCode::Encode(suit, value - 1);
        uint32 c3 = TileCode::Encode(suit, value + 1);
        if (counts[c1] > 0 && counts[c3] > 0)
            options.push_back(ChiOption(c1, tile, c3));
    }

    // tile 作右端
    if (value >= 3)
    {
        uint32 c1 = TileCode::Encode(suit, value - 2);
        uint32 c2 = TileCode::Encode(suit, value - 1);
        if (counts[c1] > 0 && counts[c2] > 0)
            options.push_back(ChiOption(c1, c2, tile));
    }

    return options;
}

bool MeldCheck::CanPong(const std::vector<uint32>& hand, uint32 tile)
{
    uint32 count = 0;
    for (size_t i = 0; i < hand.size(); ++i)
    {
        if (hand[i] == tile) ++count;
    }
    return count >= 2;
}

bool MeldCheck::CanMingKong(const std::vector<uint32>& hand, uint32 tile)
{
    uint32 count = 0;
    for (size_t i = 0; i < hand.size(); ++i)
    {
        if (hand[i] == tile) ++count;
    }
    return count >= 3;
}

std::vector<uint32> MeldCheck::CanAnKong(const std::vector<uint32>& hand)
{
    std::vector<uint32> result;
    std::map<uint32, uint32> counts = TileWall::CountTiles(hand);

    for (std::map<uint32, uint32>::const_iterator it = counts.begin();
         it != counts.end(); ++it)
    {
        if (it->second == 4)
            result.push_back(it->first);
    }
    return result;
}

std::vector<uint32> MeldCheck::CanJiaKong(const std::vector<uint32>& hand,
                                           const std::vector<Meld>& melds)
{
    std::vector<uint32> result;
    std::map<uint32, uint32> counts = TileWall::CountTiles(hand);

    for (size_t m = 0; m < melds.size(); ++m)
    {
        if (melds[m].type == MeldType::PONG && !melds[m].tiles.empty())
        {
            uint32 code = melds[m].tiles[0];
            if (counts[code] > 0)
                result.push_back(code);
        }
    }
    return result;
}

// ============================================================================
// FanCalc — 番型计算
// ============================================================================

FanResult FanCalc::CalcScore(const std::vector<uint32>& hand,
                             const std::vector<Meld>& melds,
                             uint32 winTile, bool isZiMo)
{
    FanResult result;

    // 合并所有牌
    std::vector<uint32> allTiles(hand);
    for (size_t m = 0; m < melds.size(); ++m)
        for (size_t t = 0; t < melds[m].tiles.size(); ++t)
            allTiles.push_back(melds[m].tiles[t]);

    // 自摸 (1番)
    if (isZiMo)
        result.fans.push_back(FanType::ZI_MO);

    // 碰碰胡 (2番)
    if (IsPongPong(hand, melds))
        result.fans.push_back(FanType::PONG_PONG);

    // 清一色 (4番) / 混一色 (2番) — 互斥
    if (IsQingYiSe(allTiles))
        result.fans.push_back(FanType::QING_YI_SE);
    else if (IsHunYiSe(allTiles))
        result.fans.push_back(FanType::HUN_YI_SE);

    // 七对子 (4番)
    if (melds.empty())
    {
        std::map<uint32, uint32> counts = TileWall::CountTiles(hand);
        if (WinCheck::CheckSevenPairs(counts, (uint32)hand.size()))
            result.fans.push_back(FanType::QI_DUI);
    }

    // 字一色 (8番)
    if (IsZiYiSe(allTiles))
        result.fans.push_back(FanType::ZI_YI_SE);

    // 大四喜 (8番) / 小四喜 (6番) — 互斥
    if (IsDaSiXi(hand, melds))
        result.fans.push_back(FanType::DA_SI_XI);
    else if (IsXiaoSiXi(hand, melds))
        result.fans.push_back(FanType::XIAO_SI_XI);

    // 一条龙 (2番)
    if (IsQingLong(hand, melds))
        result.fans.push_back(FanType::QING_LONG);

    // 平胡 (1番, 兜底)
    if (result.fans.empty())
        result.fans.push_back(FanType::PING_HU);

    // 总番数 & 总分
    result.totalFan = 0;
    for (size_t i = 0; i < result.fans.size(); ++i)
        result.totalFan += FAN_TABLE[result.fans[i]].value;
    result.totalScore = MahjongConfig::BASE_SCORE * result.totalFan;

    return result;
}

bool FanCalc::IsPongPong(const std::vector<uint32>& hand,
                         const std::vector<Meld>& melds)
{
    for (size_t m = 0; m < melds.size(); ++m)
    {
        if (melds[m].type == MeldType::CHI) return false;
    }

    std::map<uint32, uint32> counts = TileWall::CountTiles(hand);
    bool pairFound = false;
    for (std::map<uint32, uint32>::const_iterator it = counts.begin();
         it != counts.end(); ++it)
    {
        uint32 cnt = it->second;
        if (cnt == 0) continue;
        if (cnt == 1) return false;
        if (cnt == 2)
        {
            if (pairFound) return false;
            pairFound = true;
        }
    }
    return true;
}

bool FanCalc::IsQingYiSe(const std::vector<uint32>& tiles)
{
    if (tiles.empty()) return false;
    uint32 firstSuit = TileCode::GetSuit(tiles[0]);
    if (firstSuit > 3) return false;
    for (size_t i = 1; i < tiles.size(); ++i)
    {
        if (TileCode::GetSuit(tiles[i]) != firstSuit) return false;
    }
    return true;
}

bool FanCalc::IsHunYiSe(const std::vector<uint32>& tiles)
{
    uint32 numSuit = 0;     // 记录出现的数牌花色（0 = 未发现）
    bool hasHonor = false;

    for (size_t i = 0; i < tiles.size(); ++i)
    {
        uint32 suit = TileCode::GetSuit(tiles[i]);
        if (suit <= 3)
        {
            if (numSuit == 0)
                numSuit = suit;
            else if (numSuit != suit)
                return false;
        }
        else
        {
            hasHonor = true;
        }
    }
    return numSuit > 0 && hasHonor;
}

bool FanCalc::IsZiYiSe(const std::vector<uint32>& tiles)
{
    for (size_t i = 0; i < tiles.size(); ++i)
    {
        if (TileCode::IsNumberTile(tiles[i])) return false;
    }
    return !tiles.empty();
}

bool FanCalc::IsDaSiXi(const std::vector<uint32>& hand,
                        const std::vector<Meld>& melds)
{
    std::map<uint32, uint32> allCounts;
    for (size_t i = 0; i < hand.size(); ++i)
        ++allCounts[hand[i]];
    for (size_t m = 0; m < melds.size(); ++m)
        for (size_t t = 0; t < melds[m].tiles.size(); ++t)
            ++allCounts[melds[m].tiles[t]];

    for (uint32 v = 1; v <= 4; ++v)
    {
        uint32 code = TileCode::Encode(MahjongSuit::FENG, v);
        std::map<uint32, uint32>::const_iterator it = allCounts.find(code);
        uint32 cnt = (it != allCounts.end()) ? it->second : 0;
        if (cnt < 3) return false;
    }
    return true;
}

bool FanCalc::IsXiaoSiXi(const std::vector<uint32>& hand,
                          const std::vector<Meld>& melds)
{
    std::map<uint32, uint32> allCounts;
    for (size_t i = 0; i < hand.size(); ++i)
        ++allCounts[hand[i]];
    for (size_t m = 0; m < melds.size(); ++m)
        for (size_t t = 0; t < melds[m].tiles.size(); ++t)
            ++allCounts[melds[m].tiles[t]];

    uint32 tripletCount = 0;
    uint32 pairCount = 0;
    for (uint32 v = 1; v <= 4; ++v)
    {
        uint32 code = TileCode::Encode(MahjongSuit::FENG, v);
        std::map<uint32, uint32>::const_iterator it = allCounts.find(code);
        uint32 cnt = (it != allCounts.end()) ? it->second : 0;
        if (cnt >= 3) ++tripletCount;
        else if (cnt == 2) ++pairCount;
    }
    return tripletCount == 3 && pairCount >= 1;
}

bool FanCalc::IsQingLong(const std::vector<uint32>& hand,
                          const std::vector<Meld>& melds)
{
    std::map<uint32, uint32> allCounts;
    for (size_t i = 0; i < hand.size(); ++i)
        ++allCounts[hand[i]];
    for (size_t m = 0; m < melds.size(); ++m)
        for (size_t t = 0; t < melds[m].tiles.size(); ++t)
            ++allCounts[melds[m].tiles[t]];

    for (uint32 suit = 1; suit <= 3; ++suit)
    {
        bool hasAll = true;
        for (uint32 v = 1; v <= 9; ++v)
        {
            uint32 code = TileCode::Encode(suit, v);
            std::map<uint32, uint32>::const_iterator it = allCounts.find(code);
            if (it == allCounts.end() || it->second < 1)
            {
                hasAll = false;
                break;
            }
        }
        if (hasAll) return true;
    }
    return false;
}


// ############################################################################
//
//  第二部分: MahjongRoom — 房间状态机实现
//
// ############################################################################

MahjongRoom::MahjongRoom()
    : state_(GameState::WAITING)
    , playerCount_(MahjongConfig::PLAYER_COUNT)
    , currentPlayer_(0)
    , dealer_(0)
    , turnCount_(0)
    , discardTile_(0)
    , discardPlayer_(INVALID_INDEX)
    , drawnTile_(0)
    , listener_(NULL)
{
}

MahjongRoom::~MahjongRoom()
{
}

void MahjongRoom::Init(uint32 playerCount, IGameEventListener* listener)
{
    playerCount_ = playerCount;
    listener_ = listener;

    for (uint32 i = 0; i < playerCount_; ++i)
    {
        players_[i].Reset();
        players_[i].playerIdx = i;
        players_[i].wind = i + 1;
    }
}

void MahjongRoom::SetPlayerInfo(uint32 idx, uint64 userId, bool isHuman)
{
    if (idx >= playerCount_) return;
    players_[idx].userId = userId;
    players_[idx].isHuman = isHuman;
}

void MahjongRoom::Notify(const GameEventData& evt)
{
    if (listener_)
        listener_->OnGameEvent(evt);
}

void MahjongRoom::StartRound()
{
    wall_ = TileWall::Create();
    srand((unsigned int)time(NULL));
    TileWall::Shuffle(wall_);

    state_ = GameState::DEALING;
    turnCount_ = 0;
    discardTile_ = 0;
    discardPlayer_ = INVALID_INDEX;
    drawnTile_ = 0;

    for (uint32 i = 0; i < playerCount_; ++i)
        players_[i].ResetRound();

    // 发牌：每人 13 张
    for (uint32 round = 0; round < MahjongConfig::HAND_SIZE; ++round)
    {
        for (uint32 i = 0; i < playerCount_; ++i)
        {
            uint32 tile = TileWall::Draw(wall_);
            if (tile != INVALID_TILE)
                players_[i].AddTile(tile);
        }
    }

    for (uint32 i = 0; i < playerCount_; ++i)
        players_[i].SortHand();

    // 庄家摸第 14 张
    currentPlayer_ = dealer_;
    uint32 tile = TileWall::Draw(wall_);
    if (tile != INVALID_TILE)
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
        evt.wallRemaining = (uint32)wall_.size();
        Notify(evt);
    }
    // 通知庄家回合
    {
        GameEventData evt;
        evt.type = GameEventData::EVT_TURN_START;
        evt.playerIdx = currentPlayer_;
        evt.drawnTile = drawnTile_;
        Notify(evt);
    }
}

bool MahjongRoom::OnDiscard(uint32 playerIdx, uint32 tileCode)
{
    if (state_ != GameState::PLAYER_TURN) return false;
    if (playerIdx != currentPlayer_) return false;

    MahjongPlayer& player = players_[playerIdx];
    if (!player.RemoveTile(tileCode))
        return false;

    player.SortHand();
    player.AddDiscard(tileCode);
    drawnTile_ = 0;

    {
        GameEventData evt;
        evt.type = GameEventData::EVT_TILE_DISCARDED;
        evt.playerIdx = playerIdx;
        evt.tile = tileCode;
        Notify(evt);
    }

    CheckClaims(tileCode, playerIdx);
    return true;
}

void MahjongRoom::CheckClaims(uint32 tile, uint32 discarderIdx)
{
    hasPendingClaim_.clear();
    claimResponses_.clear();
    pendingActions_.clear();

    discardTile_ = tile;
    discardPlayer_ = discarderIdx;

    bool hasClaim = false;

    for (uint32 i = 0; i < playerCount_; ++i)
    {
        if (i == discarderIdx) continue;

        MahjongPlayer& player = players_[i];
        std::vector<ActionInfo> actions;

        // 胡
        {
            std::vector<uint32> testHand(player.hand);
            testHand.push_back(tile);
            if (WinCheck::CanWin(testHand))
            {
                ActionInfo act;
                act.action = Action::WIN;
                act.tile = tile;
                actions.push_back(act);
            }
        }

        // 明杠
        if (MeldCheck::CanMingKong(player.hand, tile))
        {
            ActionInfo act;
            act.action = Action::KONG;
            act.tile = tile;
            actions.push_back(act);
        }

        // 碰
        if (MeldCheck::CanPong(player.hand, tile))
        {
            ActionInfo act;
            act.action = Action::PONG;
            act.tile = tile;
            actions.push_back(act);
        }

        // 吃（仅下家）
        uint32 nextPlayer = (discarderIdx + 1) % playerCount_;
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

bool MahjongRoom::OnDeclareAction(uint32 playerIdx, Action::Enum action,
                                  const ChiOption& chiChoice)
{
    if (state_ != GameState::CLAIMING) return false;

    if (hasPendingClaim_.find(playerIdx) == hasPendingClaim_.end()
        || !hasPendingClaim_[playerIdx])
        return false;

    ClaimResponse resp;
    resp.playerIdx = playerIdx;
    resp.action = action;
    resp.chiChoice = chiChoice;
    resp.hasResponse = true;
    claimResponses_[playerIdx] = resp;

    // 检查是否全部响应
    bool allResponded = true;
    for (std::map<uint32, bool>::const_iterator it = hasPendingClaim_.begin();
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
        ResolveClaims();

    return true;
}

void MahjongRoom::ResolveClaims()
{
    uint32 bestPlayer = INVALID_INDEX;
    Action::Enum bestAction = Action::PASS;
    uint32 bestPriority = 0;
    ChiOption bestChi;

    for (std::map<uint32, ClaimResponse>::const_iterator it = claimResponses_.begin();
         it != claimResponses_.end(); ++it)
    {
        if (!it->second.hasResponse) continue;

        Action::Enum act = it->second.action;
        uint32 priority = GetActionPriority(act);
        if (priority > bestPriority)
        {
            bestPriority = priority;
            bestAction = act;
            bestPlayer = it->first;
            bestChi = it->second.chiChoice;
        }
    }

    if (bestAction == Action::PASS || bestPlayer == INVALID_INDEX)
    {
        NextTurn();
        return;
    }

    ExecuteAction(bestPlayer, bestAction, bestChi);
}

void MahjongRoom::ExecuteAction(uint32 playerIdx, Action::Enum action,
                                const ChiOption& chiChoice)
{
    MahjongPlayer& player = players_[playerIdx];
    uint32 tile = discardTile_;

    // ====== 胡牌 ======
    if (action == Action::WIN)
    {
        player.AddTile(tile);
        SettleWin(playerIdx, tile, false);
        return;
    }

    // ====== 明杠 ======
    else if (action == Action::KONG)
    {
        for (uint32 k = 0; k < 3; ++k)
            player.RemoveTile(tile);

        Meld meld;
        meld.type = MeldType::MING_KONG;
        meld.tiles.push_back(tile);
        meld.tiles.push_back(tile);
        meld.tiles.push_back(tile);
        meld.tiles.push_back(tile);
        meld.fromPlayer = discardPlayer_;
        player.AddMeld(meld);

        player.SortHand();
        uint32 drawn = TileWall::Draw(wall_);
        if (drawn != INVALID_TILE)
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

    // ====== 碰 ======
    else if (action == Action::PONG)
    {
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

    // ====== 吃 ======
    else if (action == Action::CHI)
    {
        for (uint32 i = 0; i < 3; ++i)
        {
            if (chiChoice.tiles[i] != tile)
                player.RemoveTile(chiChoice.tiles[i]);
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

    // 通知回合开始（除胡牌外）
    {
        GameEventData evt;
        evt.type = GameEventData::EVT_TURN_START;
        evt.playerIdx = currentPlayer_;
        evt.drawnTile = drawnTile_;
        Notify(evt);
    }
}

bool MahjongRoom::OnZiMo(uint32 playerIdx)
{
    if (state_ != GameState::PLAYER_TURN) return false;
    if (playerIdx != currentPlayer_) return false;

    MahjongPlayer& player = players_[playerIdx];
    if (!WinCheck::CanWin(player.hand)) return false;

    SettleWin(playerIdx, drawnTile_, true);
    return true;
}

bool MahjongRoom::OnAnKong(uint32 playerIdx, uint32 tileCode)
{
    if (state_ != GameState::PLAYER_TURN) return false;
    if (playerIdx != currentPlayer_) return false;

    MahjongPlayer& player = players_[playerIdx];
    std::map<uint32, uint32> counts = TileWall::CountTiles(player.hand);
    if (counts[tileCode] < 4) return false;

    for (uint32 k = 0; k < 4; ++k)
        player.RemoveTile(tileCode);

    Meld meld;
    meld.type = MeldType::AN_KONG;
    meld.tiles.push_back(tileCode);
    meld.tiles.push_back(tileCode);
    meld.tiles.push_back(tileCode);
    meld.tiles.push_back(tileCode);
    meld.fromPlayer = INVALID_INDEX;    // 暗杠无来源
    player.AddMeld(meld);

    player.SortHand();
    uint32 drawn = TileWall::Draw(wall_);
    if (drawn != INVALID_TILE)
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

bool MahjongRoom::OnJiaKong(uint32 playerIdx, uint32 tileCode)
{
    if (state_ != GameState::PLAYER_TURN) return false;
    if (playerIdx != currentPlayer_) return false;

    MahjongPlayer& player = players_[playerIdx];
    std::map<uint32, uint32> counts = TileWall::CountTiles(player.hand);
    if (counts[tileCode] < 1) return false;

    if (!player.UpgradePongToKong(tileCode)) return false;
    player.RemoveTile(tileCode);

    player.SortHand();
    uint32 drawn = TileWall::Draw(wall_);
    if (drawn != INVALID_TILE)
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

void MahjongRoom::NextTurn()
{
    currentPlayer_ = (currentPlayer_ + 1) % playerCount_;
    discardTile_ = 0;
    discardPlayer_ = INVALID_INDEX;
    ++turnCount_;

    uint32 tile = TileWall::Draw(wall_);
    if (tile == INVALID_TILE)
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

void MahjongRoom::SettleWin(uint32 winnerIdx, uint32 winTile, bool isZiMo)
{
    state_ = GameState::ROUND_END;

    MahjongPlayer& winner = players_[winnerIdx];
    FanResult fanResult = FanCalc::CalcScore(winner.hand, winner.melds,
                                              winTile, isZiMo);

    if (isZiMo)
        lastSettlement_.CalcZiMoWin(winnerIdx, fanResult.totalScore, playerCount_);
    else
        lastSettlement_.CalcDiscardWin(winnerIdx, discardPlayer_, fanResult.totalScore);
    lastSettlement_.fanResult = fanResult;

    for (uint32 i = 0; i < playerCount_; ++i)
    {
        players_[i].score += lastSettlement_.deltas[i];
        players_[i].cumulativeScore += lastSettlement_.deltas[i];
    }

    {
        GameEventData evt;
        evt.type = GameEventData::EVT_PLAYER_WIN;
        evt.playerIdx = winnerIdx;
        evt.tile = winTile;
        evt.isZiMo = isZiMo;
        evt.fanResult = fanResult;
        for (uint32 i = 0; i < playerCount_; ++i)
            evt.scoreDeltas[i] = lastSettlement_.deltas[i];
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

std::vector<ActionInfo> MahjongRoom::GetAvailableActions(uint32 playerIdx)
{
    std::vector<ActionInfo> result;
    if (state_ != GameState::PLAYER_TURN) return result;
    if (playerIdx != currentPlayer_) return result;

    MahjongPlayer& player = players_[playerIdx];

    // 自摸
    if (WinCheck::CanWin(player.hand))
    {
        ActionInfo act;
        act.action = Action::WIN;
        act.tile = drawnTile_;
        result.push_back(act);
    }

    // 暗杠
    {
        std::vector<uint32> anKongs = MeldCheck::CanAnKong(player.hand);
        for (size_t k = 0; k < anKongs.size(); ++k)
        {
            ActionInfo act;
            act.action = Action::AN_KONG;
            act.tile = anKongs[k];
            result.push_back(act);
        }
    }

    // 加杠
    {
        std::vector<uint32> jiaKongs = MeldCheck::CanJiaKong(player.hand, player.melds);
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


// ############################################################################
//
//  第三部分: MahjongAI — AI 策略实现
//
// ############################################################################

/// 简易随机浮点数 [0.0, 1.0)
static float RandFloat()
{
    return (float)(rand() % 1000) / 1000.0f;
}

uint32 MahjongAI::ChooseDiscard(const std::vector<uint32>& hand,
                                const std::vector<Meld>& melds)
{
    if (hand.empty()) return INVALID_TILE;

    std::map<uint32, uint32> counts = TileWall::CountTiles(hand);

    uint32 bestIdx = 0;
    int32 bestScore = 999999;

    for (size_t i = 0; i < hand.size(); ++i)
    {
        int32 score = EvalTileKeepValue(hand[i], counts, hand, melds);
        if (score < bestScore)
        {
            bestScore = score;
            bestIdx = (uint32)i;
        }
    }

    return hand[bestIdx];
}

int32 MahjongAI::EvalTileKeepValue(uint32 code, const std::map<uint32, uint32>& counts,
                                    const std::vector<uint32>& hand,
                                    const std::vector<Meld>& melds)
{
    uint32 suit = TileCode::GetSuit(code);
    uint32 value = TileCode::GetValue(code);

    std::map<uint32, uint32>::const_iterator cntIt = counts.find(code);
    uint32 cnt = (cntIt != counts.end()) ? cntIt->second : 0;
    int32 score = 0;

    // 数量加分
    if (cnt >= 3) score += 40;
    else if (cnt == 2) score += 20;

    // 位置加分（仅数牌）
    if (TileCode::IsNumberTile(code))
    {
        if (value == 1 || value == 9)
            score += 1;
        else if (value == 2 || value == 8)
            score += 3;
        else
            score += 5;

        // 搭子加分
        uint32 prev1Code = (value > 1) ? TileCode::Encode(suit, value - 1) : INVALID_TILE;
        uint32 prev2Code = (value > 2) ? TileCode::Encode(suit, value - 2) : INVALID_TILE;
        uint32 next1Code = (value < 9) ? TileCode::Encode(suit, value + 1) : INVALID_TILE;
        uint32 next2Code = (value < 8) ? TileCode::Encode(suit, value + 2) : INVALID_TILE;

        std::map<uint32, uint32>::const_iterator it;

        uint32 prev1 = 0;
        if (prev1Code != INVALID_TILE) {
            it = counts.find(prev1Code);
            if (it != counts.end()) prev1 = it->second;
        }
        uint32 prev2 = 0;
        if (prev2Code != INVALID_TILE) {
            it = counts.find(prev2Code);
            if (it != counts.end()) prev2 = it->second;
        }
        uint32 next1 = 0;
        if (next1Code != INVALID_TILE) {
            it = counts.find(next1Code);
            if (it != counts.end()) next1 = it->second;
        }
        uint32 next2 = 0;
        if (next2Code != INVALID_TILE) {
            it = counts.find(next2Code);
            if (it != counts.end()) next2 = it->second;
        }

        if (prev1 > 0) score += 8;
        if (next1 > 0) score += 8;
        if (prev2 > 0 && prev1 == 0) score += 4;
        if (next2 > 0 && next1 == 0) score += 4;
    }
    else
    {
        // 字牌单张不加分
        if (cnt == 1) score += 0;
    }

    // 听牌检测
    std::vector<uint32> testHand(hand);
    TileWall::RemoveFromHand(testHand, code);
    std::vector<uint32> listenResult = WinCheck::GetListening(testHand);
    if (!listenResult.empty())
        score -= 100;

    return score;
}

bool MahjongAI::DecideClaimAction(const std::vector<uint32>& hand,
                                   const std::vector<Meld>& melds,
                                   uint32 tile,
                                   const std::vector<ActionInfo>& availableActions,
                                   Action::Enum& chosenAction,
                                   ChiOption& chosenChi)
{
    chosenAction = Action::PASS;
    chosenChi = ChiOption();
    if (availableActions.empty()) return false;

    // 胡
    for (size_t a = 0; a < availableActions.size(); ++a)
    {
        if (availableActions[a].action == Action::WIN)
        {
            chosenAction = Action::WIN;
            return true;
        }
    }

    // 杠
    for (size_t a = 0; a < availableActions.size(); ++a)
    {
        if (availableActions[a].action == Action::KONG)
        {
            chosenAction = Action::KONG;
            return true;
        }
    }

    // 碰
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

    // 吃
    for (size_t a = 0; a < availableActions.size(); ++a)
    {
        if (availableActions[a].action == Action::CHI)
        {
            ChiOption bestChi;
            if (ChooseBestChi(hand, melds, tile, availableActions[a].chiOptions, bestChi))
            {
                chosenAction = Action::CHI;
                chosenChi = bestChi;
                return true;
            }
        }
    }

    return false;
}

bool MahjongAI::ShouldPong(const std::vector<uint32>& hand,
                            const std::vector<Meld>& melds,
                            uint32 tile)
{
    if (TileCode::IsHonorTile(tile)) return true;
    if (!melds.empty()) return true;
    if ((uint32)hand.size() <= 10) return true;
    return RandFloat() < 0.7f;
}

bool MahjongAI::ChooseBestChi(const std::vector<uint32>& hand,
                               const std::vector<Meld>& melds,
                               uint32 tile,
                               const std::vector<ChiOption>& chiOptions,
                               ChiOption& bestChi)
{
    if (chiOptions.empty()) return false;

    if (melds.size() >= 2)
    {
        bestChi = chiOptions[0];
        return true;
    }

    if ((uint32)hand.size() <= 7)
    {
        bestChi = chiOptions[0];
        return true;
    }

    if (RandFloat() < 0.4f)
    {
        bestChi = chiOptions[0];
        return true;
    }

    return false;
}

Action::Enum MahjongAI::DecideDrawAction(const std::vector<uint32>& hand,
                                          const std::vector<Meld>& melds,
                                          const std::vector<ActionInfo>& availableActions,
                                          uint32& outTile)
{
    outTile = 0;
    if (availableActions.empty()) return Action::PASS;

    // 自摸
    for (size_t a = 0; a < availableActions.size(); ++a)
    {
        if (availableActions[a].action == Action::WIN)
            return Action::WIN;
    }

    // 暗杠
    for (size_t a = 0; a < availableActions.size(); ++a)
    {
        if (availableActions[a].action == Action::AN_KONG)
        {
            outTile = availableActions[a].tile;
            return Action::AN_KONG;
        }
    }

    // 加杠 (80%)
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

    return Action::PASS;
}


// ############################################################################
//
//  第四部分: MahjongConfig — XML 配置加载实现
//
// ############################################################################

ConfigLoader::ConfigLoader()
{
}

ConfigLoader::~ConfigLoader()
{
}

// --- 简易 XML 标签值提取 ---

bool ConfigLoader::ExtractTagInt(const std::string& xml, const std::string& tag, uint32& outVal)
{
    std::string openTag = "<" + tag + ">";
    std::string closeTag = "</" + tag + ">";

    std::string::size_type start = xml.find(openTag);
    if (start == std::string::npos) return false;
    start += openTag.size();

    std::string::size_type end = xml.find(closeTag, start);
    if (end == std::string::npos) return false;

    std::string val = xml.substr(start, end - start);
    outVal = (uint32)atoi(val.c_str());
    return true;
}

bool ConfigLoader::ExtractTagFloat(const std::string& xml, const std::string& tag, float& outVal)
{
    std::string openTag = "<" + tag + ">";
    std::string closeTag = "</" + tag + ">";

    std::string::size_type start = xml.find(openTag);
    if (start == std::string::npos) return false;
    start += openTag.size();

    std::string::size_type end = xml.find(closeTag, start);
    if (end == std::string::npos) return false;

    std::string val = xml.substr(start, end - start);
    outVal = (float)atof(val.c_str());
    return true;
}

bool ConfigLoader::ExtractTagBool(const std::string& xml, const std::string& tag, bool& outVal)
{
    uint32 val = 0;
    if (!ExtractTagInt(xml, tag, val)) return false;
    outVal = (val != 0);
    return true;
}

bool ConfigLoader::ExtractTagStr(const std::string& xml, const std::string& tag, std::string& outStr)
{
    std::string openTag = "<" + tag + ">";
    std::string closeTag = "</" + tag + ">";

    std::string::size_type start = xml.find(openTag);
    if (start == std::string::npos) return false;
    start += openTag.size();

    std::string::size_type end = xml.find(closeTag, start);
    if (end == std::string::npos) return false;

    outStr = xml.substr(start, end - start);
    return true;
}

bool ConfigLoader::LoadFromFile(const char* xmlPath)
{
    FILE* fp = fopen(xmlPath, "rb");
    if (!fp) return false;

    fseek(fp, 0, SEEK_END);
    long fileSize = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    if (fileSize <= 0 || fileSize > 64 * 1024)
    {
        fclose(fp);
        return false;
    }

    std::string buffer;
    buffer.resize(fileSize);
    size_t readSize = fread(&buffer[0], 1, fileSize, fp);
    fclose(fp);
    buffer.resize(readSize);

    bool ok = ParseGameParams(buffer) && ParseFanConfig(buffer);
    return ok;
}

bool ConfigLoader::ParseGameParams(const std::string& xmlContent)
{
    if (xmlContent.find("<GameParams>") == std::string::npos)
        return true;    // 可选区段

    ExtractTagInt(xmlContent, "baseScore", gameParams_.baseScore);
    ExtractTagInt(xmlContent, "initialScore", gameParams_.initialScore);
    ExtractTagInt(xmlContent, "turnTimeoutSec", gameParams_.turnTimeoutSec);
    ExtractTagInt(xmlContent, "claimTimeoutSec", gameParams_.claimTimeoutSec);
    ExtractTagInt(xmlContent, "maxRounds", gameParams_.maxRounds);
    ExtractTagFloat(xmlContent, "aiThinkMin", gameParams_.aiThinkMin);
    ExtractTagFloat(xmlContent, "aiThinkMax", gameParams_.aiThinkMax);
    ExtractTagBool(xmlContent, "allowChi", gameParams_.allowChi);
    ExtractTagBool(xmlContent, "allowJiaKong", gameParams_.allowJiaKong);

    return true;
}

bool ConfigLoader::ParseFanConfig(const std::string& xmlContent)
{
    fanEntries_.clear();

    std::string::size_type cursor = 0;
    while (true)
    {
        std::string::size_type fanStart = xmlContent.find("<Fan ", cursor);
        if (fanStart == std::string::npos) break;

        std::string::size_type fanEnd = xmlContent.find("/>", fanStart);
        std::string::size_type fanEnd2 = xmlContent.find("</Fan>", fanStart);
        if (fanEnd == std::string::npos && fanEnd2 == std::string::npos) break;

        if (fanEnd2 != std::string::npos &&
            (fanEnd == std::string::npos || fanEnd2 < fanEnd))
        {
            fanEnd = fanEnd2;
        }

        std::string fanTag = xmlContent.substr(fanStart, fanEnd - fanStart + 2);

        FanConfigEntry entry;

        std::string::size_type typePos = fanTag.find("type=\"");
        if (typePos != std::string::npos)
            entry.fanType = (uint32)atoi(fanTag.c_str() + typePos + 6);

        std::string::size_type namePos = fanTag.find("name=\"");
        if (namePos != std::string::npos)
        {
            namePos += 6;
            std::string::size_type nameEnd = fanTag.find('"', namePos);
            if (nameEnd != std::string::npos)
                entry.name = fanTag.substr(namePos, nameEnd - namePos);
        }

        std::string::size_type valPos = fanTag.find("value=\"");
        if (valPos != std::string::npos)
            entry.value = (uint32)atoi(fanTag.c_str() + valPos + 7);

        std::string::size_type enPos = fanTag.find("enabled=\"");
        if (enPos != std::string::npos)
            entry.enabled = (atoi(fanTag.c_str() + enPos + 9) != 0);

        fanEntries_.push_back(entry);
        cursor = fanEnd + 1;
    }

    return true;
}

bool ConfigLoader::IsFanEnabled(uint32 fanType) const
{
    for (size_t i = 0; i < fanEntries_.size(); ++i)
    {
        if (fanEntries_[i].fanType == fanType)
            return fanEntries_[i].enabled;
    }
    return true;
}

uint32 ConfigLoader::GetFanValue(uint32 fanType) const
{
    for (size_t i = 0; i < fanEntries_.size(); ++i)
    {
        if (fanEntries_[i].fanType == fanType)
            return fanEntries_[i].value;
    }

    if (fanType < FanType::FAN_TYPE_COUNT)
        return FAN_TABLE[fanType].value;

    return 0;
}


// ############################################################################
//
//  第五部分: GameServerHandler — 请求处理器实现
//
// ############################################################################

GameServerHandler::GameServerHandler()
    : room_(NULL)
{
}

GameServerHandler::~GameServerHandler()
{
}

void GameServerHandler::BindRoom(MahjongRoom* room)
{
    room_ = room;
}

uint32 GameServerHandler::FindPlayerIdx(uint64 userId) const
{
    if (!room_) return INVALID_INDEX;

    for (uint32 i = 0; i < MahjongConfig::PLAYER_COUNT; ++i)
    {
        if (room_->GetPlayer(i).userId == userId)
            return i;
    }
    return INVALID_INDEX;
}

bool GameServerHandler::OnClientRequest(const ClientProtocol::ClientRequest& req)
{
    if (!room_) return false;

    uint32 playerIdx = FindPlayerIdx(req.userId);
    if (playerIdx == INVALID_INDEX) return false;

    switch (req.type)
    {
    case ClientProtocol::RequestType::DISCARD:
        return room_->OnDiscard(playerIdx, req.tile);

    case ClientProtocol::RequestType::DECLARE_ACTION:
        return room_->OnDeclareAction(playerIdx,
                                       static_cast<Action::Enum>(req.action),
                                       req.chiChoice);

    case ClientProtocol::RequestType::ZI_MO:
        return room_->OnZiMo(playerIdx);

    case ClientProtocol::RequestType::AN_KONG:
        return room_->OnAnKong(playerIdx, req.tile);

    case ClientProtocol::RequestType::JIA_KONG:
        return room_->OnJiaKong(playerIdx, req.tile);

    case ClientProtocol::RequestType::READY:
        return true;

    case ClientProtocol::RequestType::CHAT:
        return true;

    default:
        return false;
    }
}

bool GameServerHandler::OnCreateRoom(const SS2GS_CreateRoom& msg)
{
    if (!room_) return false;

    room_->Init(msg.playerCount, NULL);

    for (uint32 i = 0; i < msg.playerCount; ++i)
    {
        room_->SetPlayerInfo(
            msg.players[i].seatIdx,
            msg.players[i].userId,
            true
        );
    }

    room_->StartRound();
    return true;
}
