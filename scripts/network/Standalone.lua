-- ============================================================================
-- Standalone.lua - 单机模式控制器：连接 GameLogic + AI + UI
-- ============================================================================

local Defs = require("config.MahjongDefs")
local GameLogic = require("game.GameLogic")
local AI = require("game.AI")
local GameUI = require("ui.GameUI")
local MenuUI = require("ui.MenuUI")
local UI = require("urhox-libs/UI")

local Standalone = {}
Standalone.__index = Standalone

-- 积分常量
local INITIAL_SCORE = 500   -- 初始积分
local KONG_SCORE    = 16    -- 杠分

--- 创建单机模式控制器
---@return table
function Standalone.New()
    local self = setmetatable({}, Standalone)

    self.game = nil
    self.uiRoot = nil
    self.gamePanel = nil
    self.selectedIdx = nil
    self.aiTimers = {}
    self.state = "menu"
    self.settlementData = nil
    self.trackerVisible = false
    self.turnTimer = nil
    self.turnTimerMax = 15
    self.isPlayerTurn = false
    self.claimTimer = nil
    self.isClaimPhase = false

    -- 积分系统（跨局持久化）
    self.scores = { INITIAL_SCORE, INITIAL_SCORE, INITIAL_SCORE, INITIAL_SCORE }

    return self
end

--- 显示主菜单（重置积分）
function Standalone:ShowMenu()
    self.state = "menu"
    self.scores = { INITIAL_SCORE, INITIAL_SCORE, INITIAL_SCORE, INITIAL_SCORE }
    local menu = MenuUI.CreateMainMenu({
        onStartAI = function()
            self:StartGame()
        end,
        onStartOnline = function()
            print("[Standalone] 匹配对战暂未开放")
        end,
    })
    UI.SetRoot(menu, true)
    self.uiRoot = menu
end

--- 开始游戏
function Standalone:StartGame()
    self.state = "playing"
    self.selectedIdx = nil
    self.aiTimers = {}
    self.settlementData = nil
    self.trackerVisible = false
    self.claimTimer = nil
    self.isClaimPhase = false

    -- 创建游戏逻辑
    self.game = GameLogic.New(4)
    for i = 2, 4 do
        self.game.players[i].isHuman = false
    end

    -- 绑定回调
    self.game.onStateChanged = function(game, eventName, data)
        self:OnGameEvent(eventName, data)
    end

    -- 创建游戏 UI
    self.gamePanel = GameUI.Create({
        onTrackerToggle = function()
            self:ToggleTracker()
        end,
    })
    UI.SetRoot(self.gamePanel, true)
    self.uiRoot = self.gamePanel

    -- 开始一局
    self.game:StartRound()
    print("[Standalone] 游戏开始！")
end

-- ============================================================================
-- 积分系统
-- ============================================================================

--- 应用积分变化
---@param deltas table {p1, p2, p3, p4} 各玩家分数变化量
function Standalone:ApplyScoreChange(deltas)
    for i = 1, 4 do
        self.scores[i] = self.scores[i] + (deltas[i] or 0)
    end

    -- 记录日志
    local windNames = { "东(你)", "南", "西", "北" }
    for i = 1, 4 do
        local d = deltas[i] or 0
        if d ~= 0 then
            local sign = d > 0 and "+" or ""
            self:AddLog(windNames[i] .. " " .. sign .. d .. "分",
                d > 0 and { 100, 230, 120, 255 } or { 255, 100, 100, 255 })
        end
    end

    -- 播放积分变化动画
    GameUI.PlayScoreChangeAnim(self.uiRoot, deltas, self.scores)
end

--- 计算胡牌积分变化
---@param winnerIdx integer 赢家
---@param totalScore integer 总得分
---@param isZiMo boolean 是否自摸
---@param discarderIdx? integer 点炮者（非自摸时需要）
---@return table deltas
function Standalone:CalcWinDeltas(winnerIdx, totalScore, isZiMo, discarderIdx)
    local deltas = { 0, 0, 0, 0 }

    if isZiMo then
        -- 自摸：三家各付 totalScore
        for i = 1, 4 do
            if i == winnerIdx then
                deltas[i] = totalScore * 3
            else
                deltas[i] = -totalScore
            end
        end
    else
        -- 点炮：仅放铳者付
        deltas[winnerIdx] = totalScore
        if discarderIdx then
            deltas[discarderIdx] = -totalScore
        end
    end

    return deltas
end

--- 计算杠操作积分变化
---@param playerIdx integer 杠的玩家
---@param action integer 杠类型
---@param fromPlayer? integer 供杠者（明杠时）
---@return table deltas
function Standalone:CalcKongDeltas(playerIdx, action, fromPlayer)
    local deltas = { 0, 0, 0, 0 }

    if action == Defs.ACTION.AN_KONG then
        -- 暗杠：三家各付 KONG_SCORE
        for i = 1, 4 do
            if i == playerIdx then
                deltas[i] = KONG_SCORE * 3
            else
                deltas[i] = -KONG_SCORE
            end
        end
    elseif action == Defs.ACTION.KONG or action == Defs.ACTION.JIA_KONG then
        -- 明杠/加杠：供杠者付
        deltas[playerIdx] = KONG_SCORE
        if fromPlayer then
            deltas[fromPlayer] = -KONG_SCORE
        end
    end

    return deltas
end

-- ============================================================================
-- 游戏事件处理
-- ============================================================================

function Standalone:OnGameEvent(eventName, data)
    print("[Standalone] 事件: " .. eventName)

    local windNames = { "东(你)", "南", "西", "北" }

    if eventName == "game_start" then
        GameUI.ClearLog(self.uiRoot)
        self:AddLog("=== 对局开始 ===", { 255, 220, 100, 255 })
        self:RefreshUI()

    elseif eventName == "turn_start" then
        self:RefreshUI()
        local playerIdx = data.player
        local pName = windNames[playerIdx] or ("P" .. playerIdx)
        if data.drawnTile and playerIdx == 1 then
            self:AddLog(pName .. " 摸牌 " .. Defs.GetTileName(data.drawnTile))
        elseif data.drawnTile then
            self:AddLog(pName .. " 摸牌")
        end

        if playerIdx == 1 then
            self:OnPlayerTurn(data)
        else
            self.turnTimer = nil
            self.isPlayerTurn = false
            GameUI.HideTimer(self.uiRoot)
            local thinkTime = Defs.CONFIG.AI_THINK_MIN +
                math.random() * (Defs.CONFIG.AI_THINK_MAX - Defs.CONFIG.AI_THINK_MIN)
            self.aiTimers[playerIdx] = {
                time = thinkTime,
                phase = "draw_action",
            }
        end

    elseif eventName == "tile_discarded" then
        local pName = windNames[data.player] or ("P" .. data.player)
        local tName = Defs.GetTileName(data.tile) or "?"
        self:AddLog(pName .. " 打出 " .. tName)
        GameUI.PlayDiscardAnim(self.uiRoot, data.player, data.tile)
        self:RefreshUI()

    elseif eventName == "claim_available" then
        self:OnClaimAvailable(data)

    elseif eventName == "action_executed" then
        local pName = windNames[data.player] or ("P" .. data.player)
        local actionName = Defs.ACTION_NAME[data.action] or "?"
        local tName = data.tile and Defs.GetTileName(data.tile) or ""
        local color = self:_GetLogColor(data.action)
        self:AddLog(pName .. " " .. actionName .. " " .. tName, color)
        self:ShowActionNotify(data)

        -- 杠操作即时结算积分
        if data.action == Defs.ACTION.KONG or data.action == Defs.ACTION.JIA_KONG then
            local fromPlayer = nil
            -- 找到供杠者（从最新的 meld 获取）
            local player = self.game.players[data.player]
            if player then
                local lastMeld = player.melds[#player.melds]
                if lastMeld and lastMeld.from then
                    fromPlayer = lastMeld.from
                end
            end
            local deltas = self:CalcKongDeltas(data.player, data.action, fromPlayer)
            self:ApplyScoreChange(deltas)
        elseif data.action == Defs.ACTION.AN_KONG then
            local deltas = self:CalcKongDeltas(data.player, data.action)
            self:ApplyScoreChange(deltas)
        end

        self:RefreshUI()

    elseif eventName == "player_win" then
        local pName = windNames[data.player] or ("P" .. data.player)
        local method = data.isZiMo and "自摸" or "胡牌"
        self:AddLog(pName .. " " .. method .. "!", { 255, 80, 80, 255 })

        -- 计算积分变化
        local discarderIdx = nil
        if not data.isZiMo and self.game then
            discarderIdx = self.game.discardPlayer
        end
        local deltas = self:CalcWinDeltas(data.player, data.score, data.isZiMo, discarderIdx)
        self:ApplyScoreChange(deltas)

        -- 保存结算数据（含积分信息）
        self.settlementData = {
            winnerIdx = data.player,
            isZiMo = data.isZiMo,
            tile = data.tile,
            fans = data.fans,
            score = data.score,
            isDraw = false,
            deltas = deltas,
            scores = { self.scores[1], self.scores[2], self.scores[3], self.scores[4] },
        }
        self:OnPlayerWin(data)

    elseif eventName == "draw_game" then
        self:AddLog("=== 流局 ===", { 200, 200, 200, 255 })
        self.settlementData = {
            isDraw = true,
            deltas = { 0, 0, 0, 0 },
            scores = { self.scores[1], self.scores[2], self.scores[3], self.scores[4] },
        }
        self:OnDrawGame()
    end
end

--- 添加日志条目的快捷方法
function Standalone:AddLog(text, color)
    GameUI.AddLogEntry(self.uiRoot, text, color)
end

--- 根据动作类型返回日志颜色
function Standalone:_GetLogColor(action)
    if action == Defs.ACTION.WIN then
        return { 255, 80, 80, 255 }
    elseif action == Defs.ACTION.KONG or action == Defs.ACTION.AN_KONG or action == Defs.ACTION.JIA_KONG then
        return { 255, 180, 50, 255 }
    elseif action == Defs.ACTION.PONG then
        return { 100, 180, 255, 255 }
    elseif action == Defs.ACTION.CHI then
        return { 100, 220, 120, 255 }
    end
    return { 220, 220, 220, 220 }
end

--- 玩家自己的回合
function Standalone:OnPlayerTurn(data)
    local hand = self.game.players[1].hand
    if #hand > 0 then
        self.selectedIdx = #hand
    else
        self.selectedIdx = nil
    end

    self.turnTimer = self.turnTimerMax
    self.isPlayerTurn = true

    local actions = self.game:GetAvailableActions(1)
    if #actions > 0 then
        GameUI.ShowActionButtons(self.uiRoot, actions, function(action, actData)
            self:OnPlayerAction(action, actData)
        end)
    end

    self:RefreshUI()
end

--- 玩家执行特殊操作
function Standalone:OnPlayerAction(action, actData)
    self.turnTimer = nil
    self.isPlayerTurn = false

    if action == Defs.ACTION.WIN then
        self.game:OnZiMo(1)
    elseif action == Defs.ACTION.AN_KONG then
        self.game:OnAnKong(1, actData.tile)
    elseif action == Defs.ACTION.PASS then
        -- 不做什么
    end
end

--- 有人可以响应出牌
function Standalone:OnClaimAvailable(data)
    local playerClaims = data.claims[1]
    if playerClaims then
        -- 启动吃/碰/胡倒计时
        self.claimTimer = self.turnTimerMax
        self.isClaimPhase = true

        GameUI.ShowActionButtons(self.uiRoot, playerClaims, function(action, actData)
            -- 玩家做出选择，关闭倒计时
            self.claimTimer = nil
            self.isClaimPhase = false
            GameUI.HideTimer(self.uiRoot)

            local extra = nil
            if action == Defs.ACTION.CHI and actData and actData.options then
                extra = { tiles = actData.options[1] }
            end
            self.game:OnDeclareAction(1, action, extra)
        end)
    end

    for playerIdx = 2, 4 do
        if data.claims[playerIdx] then
            local thinkTime = Defs.CONFIG.AI_THINK_MIN * 0.5 +
                math.random() * Defs.CONFIG.AI_THINK_MIN
            self.aiTimers[playerIdx] = {
                time = thinkTime,
                phase = "claim",
                tile = data.tile,
                actions = data.claims[playerIdx],
            }
        end
    end
end

--- 有人胡牌
function Standalone:OnPlayerWin(data)
    self.state = "settlement"
    self:ShowSettlement()
end

--- 流局
function Standalone:OnDrawGame()
    self.state = "settlement"
    self:ShowSettlement()
end

--- 显示结算
function Standalone:ShowSettlement()
    local settlement = MenuUI.CreateSettlement(self.settlementData, {
        onContinue = function()
            self:StartGame()
        end,
        onBackToMenu = function()
            self:ShowMenu()
        end,
    })
    if self.uiRoot then
        self.uiRoot:AddChild(settlement)
    end
end

-- ============================================================================
-- 记牌器切换
-- ============================================================================

function Standalone:ToggleTracker()
    self.trackerVisible = not self.trackerVisible
    if self.uiRoot then
        local panel = self.uiRoot:FindById("tileTrackerPanel")
        if panel then
            panel:SetVisible(self.trackerVisible)
        end
        local btn = self.uiRoot:FindById("trackerToggleBtn")
        if btn then
            btn:SetText(self.trackerVisible and "关闭记牌" or "记牌器")
        end
    end
    if self.trackerVisible then
        self:RefreshUI()
    end
end

-- ============================================================================
-- 每帧更新
-- ============================================================================

function Standalone:Update(dt)
    if self.state ~= "playing" then return end
    if not self.game then return end

    -- 玩家出牌倒计时
    if self.isPlayerTurn and self.turnTimer then
        self.turnTimer = self.turnTimer - dt
        GameUI.UpdateTimer(self.uiRoot, math.max(0, self.turnTimer), self.turnTimerMax)
        if self.turnTimer <= 0 then
            self:AutoDiscard()
        end
    end

    -- 吃/碰/胡响应倒计时
    if self.isClaimPhase and self.claimTimer then
        self.claimTimer = self.claimTimer - dt
        GameUI.UpdateTimer(self.uiRoot, math.max(0, self.claimTimer), self.turnTimerMax)
        if self.claimTimer <= 0 then
            -- 超时自动"过"
            self.claimTimer = nil
            self.isClaimPhase = false
            GameUI.HideTimer(self.uiRoot)
            GameUI.HideActionButtons(self.uiRoot)
            self.game:OnDeclareAction(1, Defs.ACTION.PASS)
        end
    end

    -- 动作提示通知倒计时
    if self.notifyTimer then
        self.notifyTimer = self.notifyTimer - dt
        if self.notifyTimer <= 0 then
            self.notifyTimer = nil
            GameUI.HideActionNotify(self.uiRoot)
        end
    end

    -- AI 计时器
    local expired = {}
    for playerIdx, timer in pairs(self.aiTimers) do
        timer.time = timer.time - dt
        if timer.time <= 0 then
            expired[#expired + 1] = { idx = playerIdx, timer = timer }
        end
    end
    for _, e in ipairs(expired) do
        self.aiTimers[e.idx] = nil
        self:ProcessAI(e.idx, e.timer)
    end
end

--- 显示动作提示通知
function Standalone:ShowActionNotify(data)
    if not self.uiRoot or not data then return end
    local windNames = { "东(你)", "南", "西", "北" }
    local playerName = windNames[data.player] or ("P" .. data.player)
    local actionName = Defs.ACTION_NAME[data.action] or "?"
    local tileName = data.tile and Defs.GetTileName(data.tile) or ""

    GameUI.ShowActionNotify(self.uiRoot, playerName .. " " .. actionName .. " " .. tileName)
    self.notifyTimer = 2.0
end

--- 超时自动出牌
function Standalone:AutoDiscard()
    if not self.game then return end
    if self.game.state ~= Defs.STATE.PLAYER_TURN then return end
    if self.game.currentPlayer ~= 1 then return end

    local hand = self.game.players[1].hand
    if #hand == 0 then return end

    local idx = self.selectedIdx or #hand
    if idx < 1 or idx > #hand then idx = #hand end
    local tileCode = hand[idx]

    local ok = self.game:OnDiscard(1, tileCode)
    if ok then
        self.selectedIdx = nil
        self.turnTimer = nil
        self.isPlayerTurn = false
    end
end

--- AI 逻辑执行
function Standalone:ProcessAI(playerIdx, timer)
    if not self.game then return end
    local player = self.game.players[playerIdx]
    if not player then return end

    if timer.phase == "draw_action" then
        local actions = self.game:GetAvailableActions(playerIdx)
        local act, extra = AI.DecideDrawAction(player.hand, player.melds, actions)
        if act == Defs.ACTION.WIN then
            self.game:OnZiMo(playerIdx)
        elseif act == Defs.ACTION.AN_KONG and extra then
            self.game:OnAnKong(playerIdx, extra.tile)
        else
            self:AIDiscard(playerIdx)
        end

    elseif timer.phase == "claim" then
        local act, extra = AI.DecideClaimAction(
            player.hand, player.melds,
            timer.tile, timer.actions
        )
        self.game:OnDeclareAction(playerIdx, act, extra)

    elseif timer.phase == "discard" then
        self:AIDiscard(playerIdx)
    end
end

--- AI 出牌
function Standalone:AIDiscard(playerIdx)
    if not self.game then return end
    local player = self.game.players[playerIdx]
    local tileCode = AI.ChooseDiscard(player.hand, player.melds)
    if tileCode then
        self.game:OnDiscard(playerIdx, tileCode)
    end
end

-- ============================================================================
-- 玩家点击出牌
-- ============================================================================

function Standalone:OnTileClick(index, tileCode)
    if self.state ~= "playing" then return end
    if not self.game then return end
    if self.game.state ~= Defs.STATE.PLAYER_TURN then return end
    if self.game.currentPlayer ~= 1 then return end

    if self.selectedIdx == index then
        local ok = self.game:OnDiscard(1, tileCode)
        if ok then
            self.selectedIdx = nil
            self.turnTimer = nil
            self.isPlayerTurn = false
        end
    else
        self.selectedIdx = index
        self:RefreshUI()
    end
end

-- ============================================================================
-- UI 刷新
-- ============================================================================

function Standalone:RefreshUI()
    if not self.uiRoot or not self.game then return end

    local snapshot = self.game:GetSnapshot()
    GameUI.UpdateView(self.uiRoot, snapshot, self.selectedIdx, {
        onTileClick = function(index, code)
            self:OnTileClick(index, code)
        end,
    }, self.scores)
end

return Standalone
