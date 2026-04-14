-- ============================================================================
-- GameLogic.lua - 麻将核心游戏流程：状态机、回合管理
-- ============================================================================

local Defs = require("config.MahjongDefs")
local TileSet = require("game.TileSet")
local HandEval = require("game.HandEval")

local GameLogic = {}
GameLogic.__index = GameLogic

--- 创建新游戏实例
---@param playerCount? integer 默认4
---@return table
function GameLogic.New(playerCount)
    playerCount = playerCount or 4
    local self = setmetatable({}, GameLogic)

    self.playerCount = playerCount
    self.state = Defs.STATE.WAITING
    self.currentPlayer = 1          -- 当前回合玩家索引 (1-4)
    self.dealer = 1                 -- 庄家索引
    self.wall = {}                  -- 牌墙
    self.discardTile = nil          -- 当前被打出等待响应的牌
    self.discardPlayer = nil        -- 打出牌的玩家索引
    self.drawnTile = nil            -- 当前玩家刚摸到的牌
    self.turnCount = 0              -- 回合数

    -- 每个玩家的数据
    self.players = {}
    for i = 1, playerCount do
        self.players[i] = {
            hand = {},              -- 手牌
            melds = {},             -- 副露（吃碰杠的明牌）
            discards = {},          -- 打出的牌
            isHuman = (i == 1),     -- 默认玩家1为真人
            score = 0,
            wind = i,               -- 座风：1=东, 2=南, 3=西, 4=北
        }
    end

    -- 吃碰杠胡响应收集
    self.pendingClaims = {}         -- { playerIdx, action, tiles }
    self.claimResponses = {}        -- 已收到的响应

    -- 回调
    self.onStateChanged = nil       -- function(game, eventName, data)

    return self
end

--- 通知状态变化
function GameLogic:_Notify(eventName, data)
    if self.onStateChanged then
        self.onStateChanged(self, eventName, data)
    end
end

-- ============================================================================
-- 开局
-- ============================================================================

--- 开始一局
function GameLogic:StartRound()
    -- 创建并洗牌
    self.wall = TileSet.Create()
    TileSet.Shuffle(self.wall)
    self.state = Defs.STATE.DEALING
    self.turnCount = 0
    self.discardTile = nil
    self.discardPlayer = nil

    -- 清空玩家数据
    for i = 1, self.playerCount do
        self.players[i].hand = {}
        self.players[i].melds = {}
        self.players[i].discards = {}
    end

    -- 发牌：每人13张
    for _ = 1, Defs.CONFIG.HAND_SIZE do
        for i = 1, self.playerCount do
            local tile = TileSet.Draw(self.wall)
            if tile then
                self.players[i].hand[#self.players[i].hand + 1] = tile
            end
        end
    end

    -- 排序手牌
    for i = 1, self.playerCount do
        TileSet.Sort(self.players[i].hand)
    end

    -- 庄家摸第14张（不排序，保留在末尾，由 UI 分开显示）
    self.currentPlayer = self.dealer
    local tile = TileSet.Draw(self.wall)
    if tile then
        self.players[self.currentPlayer].hand[#self.players[self.currentPlayer].hand + 1] = tile
        self.drawnTile = tile
    end

    self.state = Defs.STATE.PLAYER_TURN
    self:_Notify("game_start", {
        dealer = self.dealer,
        wallRemaining = #self.wall,
    })
    self:_Notify("turn_start", {
        player = self.currentPlayer,
        drawnTile = self.drawnTile,
    })
end

-- ============================================================================
-- 玩家出牌
-- ============================================================================

--- 玩家出牌
---@param playerIdx integer
---@param tileCode integer
---@return boolean success
function GameLogic:OnDiscard(playerIdx, tileCode)
    if self.state ~= Defs.STATE.PLAYER_TURN then return false end
    if playerIdx ~= self.currentPlayer then return false end

    local player = self.players[playerIdx]

    -- 从手牌移除
    if not TileSet.RemoveFromHand(player.hand, tileCode) then
        return false
    end

    TileSet.Sort(player.hand)
    player.discards[#player.discards + 1] = tileCode
    self.drawnTile = nil

    self:_Notify("tile_discarded", {
        player = playerIdx,
        tile = tileCode,
    })

    -- 检查其他玩家是否能吃碰杠胡
    self:_CheckClaims(tileCode, playerIdx)

    return true
end

-- ============================================================================
-- 吃碰杠胡响应
-- ============================================================================

--- 检查打出的牌是否有人能响应
function GameLogic:_CheckClaims(tile, discarderIdx)
    self.pendingClaims = {}
    self.claimResponses = {}
    self.discardTile = tile
    self.discardPlayer = discarderIdx

    for i = 1, self.playerCount do
        if i ~= discarderIdx then
            local player = self.players[i]
            local actions = {}

            -- 检测胡
            local testHand = TileSet.Copy(player.hand)
            testHand[#testHand + 1] = tile
            if HandEval.CanWin(testHand) then
                actions[#actions + 1] = { action = Defs.ACTION.WIN }
            end

            -- 检测杠
            if HandEval.CanMingKong(player.hand, tile) then
                actions[#actions + 1] = { action = Defs.ACTION.KONG }
            end

            -- 检测碰
            if HandEval.CanPong(player.hand, tile) then
                actions[#actions + 1] = { action = Defs.ACTION.PONG }
            end

            -- 检测吃（仅下家可吃）
            local nextPlayer = (discarderIdx % self.playerCount) + 1
            if i == nextPlayer then
                local chiOptions = HandEval.CanChi(player.hand, tile)
                if #chiOptions > 0 then
                    actions[#actions + 1] = {
                        action = Defs.ACTION.CHI,
                        options = chiOptions,
                    }
                end
            end

            if #actions > 0 then
                self.pendingClaims[i] = actions
            end
        end
    end

    if next(self.pendingClaims) then
        -- 有人能响应，进入等待状态
        self.state = Defs.STATE.CLAIMING
        self:_Notify("claim_available", {
            tile = tile,
            discarder = discarderIdx,
            claims = self.pendingClaims,
        })
    else
        -- 无人响应，下家摸牌
        self:_NextTurn()
    end
end

--- 玩家提交响应
---@param playerIdx integer
---@param action integer Defs.ACTION.*
---@param extraData? table 吃牌的具体组合等
---@return boolean
function GameLogic:OnDeclareAction(playerIdx, action, extraData)
    if self.state ~= Defs.STATE.CLAIMING then return false end
    if not self.pendingClaims[playerIdx] then return false end

    self.claimResponses[playerIdx] = {
        action = action,
        extraData = extraData,
    }

    -- 如果是"过"，记录下来
    -- 检查是否所有待响应的玩家都已响应
    local allResponded = true
    for idx, _ in pairs(self.pendingClaims) do
        if not self.claimResponses[idx] then
            allResponded = false
            break
        end
    end

    if allResponded then
        self:_ResolveClaims()
    end

    return true
end

--- 裁决响应优先级
function GameLogic:_ResolveClaims()
    local bestPlayer = nil
    local bestAction = Defs.ACTION.PASS
    local bestPriority = -1
    local bestExtra = nil

    for playerIdx, response in pairs(self.claimResponses) do
        local act = response.action
        local priority = Defs.ACTION_PRIORITY[act] or 0
        if priority > bestPriority then
            bestPriority = priority
            bestAction = act
            bestPlayer = playerIdx
            bestExtra = response.extraData
        end
    end

    if bestAction == Defs.ACTION.PASS or bestPlayer == nil then
        -- 全部过，下家摸牌
        self:_NextTurn()
        return
    end

    -- 执行最高优先级的动作
    self:_ExecuteAction(bestPlayer, bestAction, bestExtra)
end

--- 执行吃碰杠胡动作
function GameLogic:_ExecuteAction(playerIdx, action, extraData)
    local player = self.players[playerIdx]
    local tile = self.discardTile

    if action == Defs.ACTION.WIN then
        -- 胡牌
        player.hand[#player.hand + 1] = tile
        self.state = Defs.STATE.ROUND_END
        local fans, totalScore = HandEval.CalcScore(
            player.hand, player.melds, tile, false
        )
        self:_Notify("player_win", {
            player = playerIdx,
            tile = tile,
            fans = fans,
            score = totalScore,
            isZiMo = false,
        })

    elseif action == Defs.ACTION.KONG then
        -- 明杠
        for _ = 1, 3 do
            TileSet.RemoveFromHand(player.hand, tile)
        end
        player.melds[#player.melds + 1] = {
            type = Defs.MELD.MING_KONG,
            tiles = { tile, tile, tile, tile },
            from = self.discardPlayer,
        }
        -- 杠后摸牌（摸到的牌放末尾，前面的排序）
        local drawn = TileSet.Draw(self.wall)
        TileSet.Sort(player.hand)
        if drawn then
            player.hand[#player.hand + 1] = drawn
            self.drawnTile = drawn
        end
        self.currentPlayer = playerIdx
        self.state = Defs.STATE.PLAYER_TURN
        self:_Notify("action_executed", {
            player = playerIdx,
            action = action,
            tile = tile,
            drawnTile = drawn,
        })

    elseif action == Defs.ACTION.PONG then
        -- 碰
        TileSet.RemoveFromHand(player.hand, tile)
        TileSet.RemoveFromHand(player.hand, tile)
        player.melds[#player.melds + 1] = {
            type = Defs.MELD.PONG,
            tiles = { tile, tile, tile },
            from = self.discardPlayer,
        }
        TileSet.Sort(player.hand)
        self.currentPlayer = playerIdx
        self.state = Defs.STATE.PLAYER_TURN
        self.drawnTile = nil
        self:_Notify("action_executed", {
            player = playerIdx,
            action = action,
            tile = tile,
        })

    elseif action == Defs.ACTION.CHI then
        -- 吃
        local chiTiles = extraData and extraData.tiles
        if chiTiles then
            for _, ct in ipairs(chiTiles) do
                if ct ~= tile then
                    TileSet.RemoveFromHand(player.hand, ct)
                end
            end
            player.melds[#player.melds + 1] = {
                type = Defs.MELD.CHI,
                tiles = chiTiles,
                from = self.discardPlayer,
            }
        end
        TileSet.Sort(player.hand)
        self.currentPlayer = playerIdx
        self.state = Defs.STATE.PLAYER_TURN
        self.drawnTile = nil
        self:_Notify("action_executed", {
            player = playerIdx,
            action = action,
            tile = tile,
        })
    end

    self:_Notify("turn_start", {
        player = self.currentPlayer,
        drawnTile = self.drawnTile,
    })
end

-- ============================================================================
-- 自摸 / 暗杠 / 加杠（摸牌后的操作）
-- ============================================================================

--- 玩家宣布自摸
---@param playerIdx integer
---@return boolean
function GameLogic:OnZiMo(playerIdx)
    if self.state ~= Defs.STATE.PLAYER_TURN then return false end
    if playerIdx ~= self.currentPlayer then return false end

    local player = self.players[playerIdx]
    if not HandEval.CanWin(player.hand) then return false end

    self.state = Defs.STATE.ROUND_END
    local fans, totalScore = HandEval.CalcScore(
        player.hand, player.melds, self.drawnTile, true
    )
    self:_Notify("player_win", {
        player = playerIdx,
        tile = self.drawnTile,
        fans = fans,
        score = totalScore,
        isZiMo = true,
    })
    return true
end

--- 玩家暗杠
---@param playerIdx integer
---@param tileCode integer
---@return boolean
function GameLogic:OnAnKong(playerIdx, tileCode)
    if self.state ~= Defs.STATE.PLAYER_TURN then return false end
    if playerIdx ~= self.currentPlayer then return false end

    local player = self.players[playerIdx]
    local counts = TileSet.CountTiles(player.hand)
    if (counts[tileCode] or 0) < 4 then return false end

    for _ = 1, 4 do
        TileSet.RemoveFromHand(player.hand, tileCode)
    end
    player.melds[#player.melds + 1] = {
        type = Defs.MELD.AN_KONG,
        tiles = { tileCode, tileCode, tileCode, tileCode },
    }
    -- 杠后摸牌（先排序，新牌放末尾）
    TileSet.Sort(player.hand)
    local drawn = TileSet.Draw(self.wall)
    if drawn then
        player.hand[#player.hand + 1] = drawn
        self.drawnTile = drawn
    end
    self:_Notify("action_executed", {
        player = playerIdx,
        action = Defs.ACTION.AN_KONG,
        tile = tileCode,
        drawnTile = drawn,
    })
    self:_Notify("turn_start", {
        player = self.currentPlayer,
        drawnTile = self.drawnTile,
    })
    return true
end

-- ============================================================================
-- 回合切换
-- ============================================================================

function GameLogic:_NextTurn()
    self.currentPlayer = (self.currentPlayer % self.playerCount) + 1
    self.discardTile = nil
    self.discardPlayer = nil
    self.turnCount = self.turnCount + 1

    -- 摸牌
    local tile = TileSet.Draw(self.wall)
    if not tile then
        -- 牌墙空了，流局
        self.state = Defs.STATE.ROUND_END
        self:_Notify("draw_game", {})
        return
    end

    local player = self.players[self.currentPlayer]
    -- 先排序已有手牌，再把新摸的牌放末尾（UI 分开显示）
    TileSet.Sort(player.hand)
    player.hand[#player.hand + 1] = tile
    self.drawnTile = tile

    self.state = Defs.STATE.PLAYER_TURN
    self:_Notify("turn_start", {
        player = self.currentPlayer,
        drawnTile = tile,
    })
end

-- ============================================================================
-- 查询接口
-- ============================================================================

--- 获取玩家的可用操作列表（摸牌后）
---@param playerIdx integer
---@return table[] actions
function GameLogic:GetAvailableActions(playerIdx)
    local player = self.players[playerIdx]
    local actions = {}

    if self.state == Defs.STATE.PLAYER_TURN and playerIdx == self.currentPlayer then
        -- 自摸检测
        if HandEval.CanWin(player.hand) then
            actions[#actions + 1] = { action = Defs.ACTION.WIN }
        end
        -- 暗杠检测
        local anKongs = HandEval.CanAnKong(player.hand)
        for _, code in ipairs(anKongs) do
            actions[#actions + 1] = { action = Defs.ACTION.AN_KONG, tile = code }
        end
        -- 加杠检测
        local jiaKongs = HandEval.CanJiaKong(player.hand, player.melds)
        for _, code in ipairs(jiaKongs) do
            actions[#actions + 1] = { action = Defs.ACTION.JIA_KONG, tile = code }
        end
    end

    return actions
end

--- 获取剩余牌数
function GameLogic:GetWallRemaining()
    return #self.wall
end

--- 获取游戏快照（供UI渲染）
function GameLogic:GetSnapshot()
    return {
        state = self.state,
        currentPlayer = self.currentPlayer,
        dealer = self.dealer,
        wallRemaining = #self.wall,
        turnCount = self.turnCount,
        discardTile = self.discardTile,
        discardPlayer = self.discardPlayer,
        drawnTile = self.drawnTile,
        players = self.players,
        pendingClaims = self.pendingClaims,
    }
end

return GameLogic
