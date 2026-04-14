-- ============================================================================
-- GameUI.lua - 麻将游戏主界面（牌桌、手牌、出牌区、操作按钮）
-- ============================================================================

local UI = require("urhox-libs/UI")
local Defs = require("config.MahjongDefs")
local TileRenderer = require("ui.TileRenderer")
local TileTrackerUI = require("ui.TileTrackerUI")
local TenpaiHintUI = require("ui.TenpaiHintUI")

local GameUI = {}

-- 风位名称
local WIND_NAMES = { "东", "南", "西", "北" }

--- 创建游戏主界面
---@param callbacks table { onDiscard, onAction, onPass }
---@return table rootPanel
function GameUI.Create(callbacks)
    callbacks = callbacks or {}

    local root = UI.Panel {
        id = "gameRoot",
        width = "100%",
        height = "100%",
        backgroundGradient = {
            type = "radial",
            from = { 35, 110, 70, 255 },
            to = { 12, 55, 35, 255 },
        },
        flexDirection = "column",
        children = {
            -- 顶部：对面玩家（北/对面）
            GameUI._CreateOpponentArea("top", 3),
            -- 中间区域
            UI.Panel {
                flex = 1,
                flexDirection = "row",
                children = {
                    -- 左侧：西家
                    GameUI._CreateSidePlayer("left", 4),
                    -- 中间：牌桌中心
                    GameUI._CreateCenterArea(callbacks),
                    -- 右侧：南家 + 听牌提示
                    GameUI._CreateRightArea(),
                },
            },
            -- 底部：玩家自己（东）
            GameUI._CreatePlayerArea(callbacks),
        },
    }

    -- 追加记牌器浮层
    root:AddChild(TileTrackerUI.Create())

    -- 出牌动画浮层
    root:AddChild(UI.Panel {
        id = "discardAnimOverlay",
        position = "absolute",
        width = "100%",
        height = "100%",
        justifyContent = "center",
        alignItems = "center",
        visible = false,
        children = {
            UI.Panel {
                id = "discardAnimContainer",
                flexDirection = "column",
                alignItems = "center",
                gap = 4,
                opacity = 0,
                transition = "opacity 0.2s easeOut, scale 0.25s easeOutBack",
                children = {
                    UI.Label {
                        id = "discardAnimPlayer",
                        text = "",
                        fontSize = 12,
                        fontColor = { 255, 255, 200, 220 },
                    },
                    UI.Panel {
                        id = "discardAnimTile",
                        alignItems = "center",
                        justifyContent = "center",
                    },
                },
            },
        },
    })

    -- 积分变化浮动通知
    root:AddChild(UI.Panel {
        id = "scoreChangeOverlay",
        position = "absolute",
        width = "100%",
        height = "100%",
        justifyContent = "center",
        alignItems = "center",
        visible = false,
        children = {
            UI.Panel {
                id = "scoreChangeContainer",
                flexDirection = "column",
                alignItems = "center",
                gap = 6,
                backgroundColor = { 0, 0, 0, 160 },
                borderRadius = 12,
                padding = 16,
                boxShadow = {
                    { x = 0, y = 4, blur = 16, color = { 0, 0, 0, 100 } },
                },
            },
        },
    })

    -- 操作日志浮层（右下角）
    root:AddChild(UI.Panel {
        id = "actionLogPanel",
        position = "absolute",
        right = 4,
        bottom = 100,
        width = 155,
        maxHeight = 180,
        backgroundColor = { 0, 0, 0, 130 },
        borderRadius = 8,
        borderWidth = 1,
        borderColor = { 60, 140, 90, 60 },
        padding = 6,
        flexDirection = "column",
        children = {
            UI.Label {
                text = "操作日志",
                fontSize = 10,
                fontColor = { 255, 220, 100, 200 },
                marginBottom = 3,
            },
            UI.Panel {
                id = "actionLogList",
                flexDirection = "column",
                gap = 2,
                overflow = "scroll",
                flex = 1,
            },
        },
    })

    return root
end

-- ============================================================================
-- 对手区域（顶部 - 北家）
-- ============================================================================

function GameUI._CreateOpponentArea(position, playerIdx)
    return UI.Panel {
        id = "opponent_" .. position,
        height = 60,
        flexDirection = "row",
        justifyContent = "center",
        alignItems = "center",
        paddingHorizontal = 16,
        children = {
            -- 风位标记 + 玩家名
            UI.Panel {
                flexDirection = "row",
                alignItems = "center",
                gap = 6,
                marginRight = 10,
                children = {
                    UI.Panel {
                        width = 26,
                        height = 26,
                        borderRadius = 13,
                        backgroundColor = { 60, 130, 90, 200 },
                        justifyContent = "center",
                        alignItems = "center",
                        boxShadow = {
                            { x = 0, y = 1, blur = 3, color = { 0, 0, 0, 60 } },
                        },
                        children = {
                            UI.Label {
                                text = WIND_NAMES[playerIdx] or "?",
                                fontSize = 12,
                                fontColor = { 255, 255, 255, 255 },
                            },
                        },
                    },
                    UI.Label {
                        id = "name_p" .. playerIdx,
                        text = "玩家" .. playerIdx,
                        fontSize = 11,
                        fontColor = { 200, 220, 200, 255 },
                    },
                    UI.Label {
                        id = "score_p" .. playerIdx,
                        text = "500",
                        fontSize = 12,
                        fontColor = { 255, 215, 80, 255 },
                    },
                },
            },
            -- 手牌（背面）
            UI.Panel {
                id = "hand_p" .. playerIdx,
                flexDirection = "row",
                gap = 1,
            },
            -- 副露
            UI.Panel {
                id = "melds_p" .. playerIdx,
                flexDirection = "row",
                marginLeft = 8,
            },
        },
    }
end

-- ============================================================================
-- 侧面玩家
-- ============================================================================

function GameUI._CreateSidePlayer(side, playerIdx)
    local windName = WIND_NAMES[playerIdx] or ("P" .. playerIdx)
    return UI.Panel {
        id = "side_" .. side,
        width = 90,
        flexDirection = "column",
        justifyContent = "center",
        alignItems = "center",
        paddingVertical = 8,
        backgroundColor = { 0, 0, 0, 35 },
        borderRadius = 8,
        borderWidth = 1,
        borderColor = { 80, 160, 110, 40 },
        marginHorizontal = 2,
        children = {
            -- 风位标记
            UI.Panel {
                width = 30,
                height = 30,
                borderRadius = 15,
                backgroundColor = { 60, 130, 90, 200 },
                justifyContent = "center",
                alignItems = "center",
                boxShadow = {
                    { x = 0, y = 1, blur = 4, color = { 0, 0, 0, 60 } },
                },
                marginBottom = 4,
                children = {
                    UI.Label {
                        text = windName,
                        fontSize = 13,
                        fontColor = { 255, 255, 255, 255 },
                    },
                },
            },
            UI.Label {
                id = "name_p" .. playerIdx,
                text = "玩家" .. playerIdx,
                fontSize = 10,
                fontColor = { 200, 220, 200, 230 },
                marginBottom = 2,
            },
            -- 积分
            UI.Label {
                id = "score_p" .. playerIdx,
                text = "500",
                fontSize = 13,
                fontColor = { 255, 215, 80, 255 },
                marginBottom = 4,
            },
            -- 手牌（竖向排列的背面小牌）
            UI.Panel {
                id = "hand_p" .. playerIdx,
                flexDirection = "column",
                gap = -4,
                alignItems = "center",
                marginBottom = 4,
            },
            -- 副露（纵向排列，避免溢出）
            UI.Panel {
                id = "melds_p" .. playerIdx,
                flexDirection = "column",
                alignItems = "center",
                gap = 3,
                marginTop = 4,
            },
        },
    }
end

-- ============================================================================
-- 中心牌桌
-- ============================================================================

function GameUI._CreateCenterArea(callbacks)
    callbacks = callbacks or {}
    return UI.Panel {
        id = "centerArea",
        flex = 1,
        justifyContent = "center",
        alignItems = "center",
        children = {
            -- 信息面板
            UI.Panel {
                id = "infoPanel",
                width = 220,
                padding = 12,
                backgroundColor = { 0, 0, 0, 90 },
                borderRadius = 10,
                borderWidth = 1,
                borderColor = { 80, 160, 110, 50 },
                boxShadow = {
                    { x = 0, y = 2, blur = 8, color = { 0, 0, 0, 60 } },
                },
                alignItems = "center",
                gap = 3,
                children = {
                    UI.Label {
                        id = "roundInfo",
                        text = "等待开始",
                        fontSize = 14,
                        fontColor = { 255, 255, 255, 255 },
                    },
                    UI.Label {
                        id = "wallInfo",
                        text = "",
                        fontSize = 11,
                        fontColor = { 180, 210, 190, 200 },
                    },
                    UI.Label {
                        id = "turnInfo",
                        text = "",
                        fontSize = 13,
                        fontColor = { 255, 220, 100, 255 },
                    },
                },
            },
            -- 动作提示通知
            UI.Panel {
                id = "actionNotify",
                position = "absolute",
                top = 8,
                width = "100%",
                alignItems = "center",
                visible = false,
                children = {
                    UI.Label {
                        id = "actionNotifyText",
                        text = "",
                        fontSize = 16,
                        fontColor = { 255, 255, 100, 255 },
                        backgroundColor = { 0, 0, 0, 170 },
                        paddingHorizontal = 18,
                        paddingVertical = 6,
                        borderRadius = 10,
                        boxShadow = {
                            { x = 0, y = 2, blur = 8, color = { 0, 0, 0, 80 } },
                        },
                    },
                },
            },
            -- 记牌器按钮
            UI.Button {
                id = "trackerToggleBtn",
                text = "记牌器",
                fontSize = 11,
                width = 70,
                height = 28,
                backgroundColor = { 50, 120, 80, 220 },
                borderRadius = 8,
                boxShadow = {
                    { x = 0, y = 1, blur = 3, color = { 0, 0, 0, 50 } },
                },
                marginTop = 6,
                transition = "all 0.15s easeOut",
                onClick = function(self)
                    if callbacks.onTrackerToggle then
                        callbacks.onTrackerToggle()
                    end
                end,
            },
            -- 最近出牌区
            UI.Panel {
                id = "discardArea",
                marginTop = 8,
                flexDirection = "row",
                flexWrap = "wrap",
                justifyContent = "center",
                gap = 1,
                maxWidth = 260,
                backgroundColor = { 0, 0, 0, 30 },
                borderRadius = 6,
                padding = 4,
            },
        },
    }
end

--- 右侧区域：玩家2（南）信息 + 听牌提示
function GameUI._CreateRightArea()
    return UI.Panel {
        id = "side_right",
        width = 130,
        flexDirection = "column",
        justifyContent = "center",
        alignItems = "center",
        gap = 8,
        children = {
            GameUI._CreateSidePlayer("right_inner", 2),
            TenpaiHintUI.Create(),
        },
    }
end

-- ============================================================================
-- 玩家自己的区域
-- ============================================================================

function GameUI._CreatePlayerArea(callbacks)
    return UI.Panel {
        id = "playerArea",
        flexDirection = "column",
        alignItems = "center",
        paddingBottom = 8,
        paddingTop = 4,
        children = {
            -- 玩家信息行（风位 + 名字 + 积分）
            UI.Panel {
                flexDirection = "row",
                alignItems = "center",
                gap = 6,
                marginBottom = 4,
                children = {
                    UI.Panel {
                        width = 24,
                        height = 24,
                        borderRadius = 12,
                        backgroundColor = { 200, 160, 40, 230 },
                        justifyContent = "center",
                        alignItems = "center",
                        boxShadow = {
                            { x = 0, y = 1, blur = 3, color = { 200, 160, 40, 80 } },
                        },
                        children = {
                            UI.Label {
                                text = "东",
                                fontSize = 11,
                                fontColor = { 255, 255, 255, 255 },
                            },
                        },
                    },
                    UI.Label {
                        id = "name_p1",
                        text = "你",
                        fontSize = 12,
                        fontColor = { 255, 255, 255, 255 },
                    },
                    UI.Label {
                        id = "score_p1",
                        text = "500",
                        fontSize = 14,
                        fontColor = { 255, 215, 80, 255 },
                    },
                },
            },
            -- 倒计时
            UI.Panel {
                id = "timerBar",
                flexDirection = "column",
                alignItems = "center",
                marginBottom = 4,
                visible = false,
                children = {
                    UI.Panel {
                        id = "timerBarBg",
                        width = 200,
                        height = 5,
                        backgroundColor = { 50, 50, 50, 150 },
                        borderRadius = 3,
                        children = {
                            UI.Panel {
                                id = "timerBarFill",
                                position = "absolute",
                                left = 0,
                                top = 0,
                                width = 200,
                                height = 5,
                                backgroundColor = { 80, 200, 120, 255 },
                                borderRadius = 3,
                            },
                        },
                    },
                    UI.Label {
                        id = "timerText",
                        text = "15",
                        fontSize = 12,
                        fontColor = { 255, 255, 255, 255 },
                        marginTop = 1,
                    },
                },
            },
            -- 操作按钮行
            UI.Panel {
                id = "actionBar",
                flexDirection = "row",
                justifyContent = "center",
                gap = 8,
                marginBottom = 6,
                visible = false,
            },
            -- 副露
            UI.Panel {
                id = "melds_p1",
                flexDirection = "row",
                marginBottom = 4,
            },
            -- 手牌行
            UI.Panel {
                id = "handRow",
                flexDirection = "row",
                justifyContent = "center",
                alignItems = "flex-end",
                paddingHorizontal = 8,
            },
        },
    }
end

-- ============================================================================
-- 更新接口
-- ============================================================================

--- 更新整个游戏界面
---@param root table UI 根元素
---@param snapshot table GameLogic:GetSnapshot() 返回值
---@param selectedIdx? integer 选中的手牌索引（1-based）
---@param callbacks table { onTileClick(index, code) }
---@param scores? table {p1, p2, p3, p4} 各玩家积分
function GameUI.UpdateView(root, snapshot, selectedIdx, callbacks, scores)
    callbacks = callbacks or {}
    if not root or not snapshot then return end

    -- 更新积分显示
    if scores then
        for i = 1, 4 do
            local scoreLabel = root:FindById("score_p" .. i)
            if scoreLabel then
                scoreLabel:SetText(tostring(scores[i] or 0))
            end
        end
    end

    -- 更新信息面板
    local roundInfo = root:FindById("roundInfo")
    local wallInfo = root:FindById("wallInfo")
    local turnInfo = root:FindById("turnInfo")

    if roundInfo then
        if snapshot.state == Defs.STATE.WAITING then
            roundInfo:SetText("等待开始")
        elseif snapshot.state == Defs.STATE.ROUND_END then
            roundInfo:SetText("本局结束")
        else
            roundInfo:SetText("对局进行中")
        end
    end
    if wallInfo then
        wallInfo:SetText("余牌: " .. (snapshot.wallRemaining or 0))
    end
    if turnInfo then
        if snapshot.state == Defs.STATE.PLAYER_TURN or snapshot.state == Defs.STATE.CLAIMING then
            local cp = snapshot.currentPlayer or 1
            if cp == 1 then
                turnInfo:SetText("你的回合")
            else
                turnInfo:SetText(WIND_NAMES[cp] .. "家的回合")
            end
        else
            turnInfo:SetText("")
        end
    end

    -- 更新玩家1手牌
    local handRow = root:FindById("handRow")
    if handRow and snapshot.players and snapshot.players[1] then
        handRow:ClearChildren()
        local hand = snapshot.players[1].hand
        local drawnTile = snapshot.drawnTile
        local isMyTurn = (snapshot.currentPlayer == 1 and
            snapshot.state == Defs.STATE.PLAYER_TURN)

        local hasDrawn = isMyTurn and drawnTile and #hand > 0
            and hand[#hand] == drawnTile

        local sortedCount = hasDrawn and (#hand - 1) or #hand

        local sortedPanel = UI.Panel {
            flexDirection = "row",
            gap = TileRenderer.TILE_GAP,
            alignItems = "flex-end",
        }
        for i = 1, sortedCount do
            local code = hand[i]
            sortedPanel:AddChild(TileRenderer.CreateTile(code, {
                faceUp = true,
                selected = (selectedIdx == i),
                onTileClick = function(tileCode)
                    if callbacks.onTileClick then
                        callbacks.onTileClick(i, tileCode)
                    end
                end,
            }))
        end
        handRow:AddChild(sortedPanel)

        if hasDrawn then
            handRow:AddChild(UI.Panel { width = 10 })
            local drawIdx = #hand
            local drawCode = hand[drawIdx]
            handRow:AddChild(TileRenderer.CreateTile(drawCode, {
                faceUp = true,
                selected = (selectedIdx == drawIdx),
                highlighted = true,
                onTileClick = function(tileCode)
                    if callbacks.onTileClick then
                        callbacks.onTileClick(drawIdx, tileCode)
                    end
                end,
            }))
        end
    end

    -- 更新玩家1副露
    local meldsP1 = root:FindById("melds_p1")
    if meldsP1 and snapshot.players and snapshot.players[1] then
        meldsP1:ClearChildren()
        local melds = snapshot.players[1].melds
        if #melds > 0 then
            meldsP1:AddChild(TileRenderer.CreateMeldsPanel(melds))
        end
    end

    -- 更新对手信息
    for i = 2, 4 do
        if snapshot.players and snapshot.players[i] then
            local n = #snapshot.players[i].hand

            -- 所有对手都渲染背面牌
            local oppHand = root:FindById("hand_p" .. i)
            if oppHand then
                oppHand:ClearChildren()
                if i == 3 then
                    -- 顶部玩家：横向排列（在 _CreateOpponentArea 中已是 row 布局）
                    for _ = 1, math.min(n, 14) do
                        oppHand:AddChild(TileRenderer.CreateTile(0, {
                            faceUp = false,
                            small = true,
                        }))
                    end
                else
                    -- 侧面玩家（2和4）：竖向排列小牌
                    local showCount = math.min(n, 13)
                    for _ = 1, showCount do
                        oppHand:AddChild(TileRenderer.CreateTile(0, {
                            faceUp = false,
                            mini = true,
                        }))
                    end
                end
            end

            -- 对手副露
            local meldsPanel = root:FindById("melds_p" .. i)
            if meldsPanel then
                meldsPanel:ClearChildren()
                local melds = snapshot.players[i].melds
                if #melds > 0 then
                    if i == 2 or i == 4 then
                        -- 侧面玩家：每组副露独立一行（外层已是column）
                        for _, meld in ipairs(melds) do
                            local meldRow = UI.Panel {
                                flexDirection = "row",
                                gap = 1,
                            }
                            for _, code in ipairs(meld.tiles) do
                                local faceUp = (meld.type ~= Defs.MELD.AN_KONG)
                                meldRow:AddChild(TileRenderer.CreateTile(code, {
                                    faceUp = faceUp,
                                    small = true,
                                }))
                            end
                            meldsPanel:AddChild(meldRow)
                        end
                    else
                        meldsPanel:AddChild(TileRenderer.CreateMeldsPanel(melds))
                    end
                end
            end
        end
    end

    -- 更新出牌区
    local discardArea = root:FindById("discardArea")
    if discardArea then
        discardArea:ClearChildren()
        local allDiscards = {}
        for i = 1, 4 do
            if snapshot.players[i] then
                for _, code in ipairs(snapshot.players[i].discards) do
                    allDiscards[#allDiscards + 1] = code
                end
            end
        end
        local start = math.max(1, #allDiscards - 23)
        for i = start, #allDiscards do
            discardArea:AddChild(TileRenderer.CreateTile(allDiscards[i], {
                faceUp = true,
                small = true,
            }))
        end
    end

    -- 更新记牌器
    TileTrackerUI.Update(root, snapshot)

    -- 更新听牌提示
    TenpaiHintUI.Update(root, snapshot)
end

--- 显示操作按钮
---@param root table
---@param actions table[] 可选动作
---@param onAction function(action, extraData)
function GameUI.ShowActionButtons(root, actions, onAction)
    local bar = root:FindById("actionBar")
    if not bar then return end

    bar:ClearChildren()
    bar:SetVisible(true)

    for _, act in ipairs(actions) do
        local actionName = Defs.ACTION_NAME[act.action] or "?"
        local btnColor = GameUI._GetActionColor(act.action)
        bar:AddChild(UI.Button {
            text = actionName,
            fontSize = 14,
            width = 64,
            height = 36,
            backgroundColor = btnColor,
            borderRadius = 8,
            boxShadow = {
                { x = 0, y = 2, blur = 6, color = { 0, 0, 0, 60 } },
            },
            transition = "all 0.15s easeOut",
            onClick = function(self)
                bar:SetVisible(false)
                if onAction then
                    onAction(act.action, act)
                end
            end,
        })
    end

    -- "过"按钮
    bar:AddChild(UI.Button {
        text = "过",
        fontSize = 14,
        width = 64,
        height = 36,
        backgroundColor = { 80, 80, 80, 200 },
        borderRadius = 8,
        boxShadow = {
            { x = 0, y = 2, blur = 6, color = { 0, 0, 0, 50 } },
        },
        transition = "all 0.15s easeOut",
        onClick = function(self)
            bar:SetVisible(false)
            if onAction then
                onAction(Defs.ACTION.PASS, nil)
            end
        end,
    })
end

--- 隐藏操作按钮
function GameUI.HideActionButtons(root)
    local bar = root:FindById("actionBar")
    if bar then
        bar:SetVisible(false)
    end
end

--- 更新出牌倒计时 UI
function GameUI.UpdateTimer(root, timeLeft, timeMax)
    if not root then return end
    local timerBar = root:FindById("timerBar")
    if not timerBar then return end

    if not timeLeft or timeLeft < 0 then
        timerBar:SetVisible(false)
        return
    end

    timerBar:SetVisible(true)

    local timerText = root:FindById("timerText")
    if timerText then
        timerText:SetText(tostring(math.ceil(timeLeft)))
    end

    local fill = root:FindById("timerBarFill")
    if fill then
        local ratio = timeLeft / timeMax
        local barWidth = math.max(0, math.floor(200 * ratio))
        local barColor
        if timeLeft <= 5 then
            barColor = { 230, 60, 60, 255 }
        elseif timeLeft <= 10 then
            barColor = { 230, 180, 40, 255 }
        else
            barColor = { 80, 200, 120, 255 }
        end
        fill:SetStyle({ width = barWidth, backgroundColor = barColor })
    end

    if timerText then
        if timeLeft <= 5 then
            timerText:SetFontColor({ 255, 100, 100, 255 })
        else
            timerText:SetFontColor({ 255, 255, 255, 255 })
        end
    end
end

--- 播放出牌动画
function GameUI.PlayDiscardAnim(root, playerIdx, tileCode)
    if not root then return end
    local overlay = root:FindById("discardAnimOverlay")
    local container = root:FindById("discardAnimContainer")
    local playerLabel = root:FindById("discardAnimPlayer")
    local tileSlot = root:FindById("discardAnimTile")
    if not overlay or not container or not playerLabel or not tileSlot then return end

    local names = { "你", "南", "西", "北" }
    playerLabel:SetText((names[playerIdx] or "?") .. " 打出")

    tileSlot:ClearChildren()
    tileSlot:AddChild(TileRenderer.CreateTile(tileCode, {
        faceUp = true,
        small = false,
    }))

    overlay:SetVisible(true)
    container:SetStyle({ opacity = 0, scale = 0.3 })
    container:SetStyle({ opacity = 1, scale = 1.2 })

    container:Animate({
        keyframes = {
            [0]   = { opacity = 1, scale = 1.2 },
            [0.3] = { opacity = 1, scale = 1.0 },
            [0.7] = { opacity = 1, scale = 1.0 },
            [1]   = { opacity = 0, scale = 0.8 },
        },
        duration = 1.0,
        easing = "easeInOut",
        fillMode = "forwards",
        onComplete = function()
            overlay:SetVisible(false)
        end,
    })
end

--- 播放积分变化动画
---@param root table
---@param deltas table {p1, p2, p3, p4} 分数变化量
---@param scores table {p1, p2, p3, p4} 变化后的总分
function GameUI.PlayScoreChangeAnim(root, deltas, scores)
    if not root then return end
    local overlay = root:FindById("scoreChangeOverlay")
    local container = root:FindById("scoreChangeContainer")
    if not overlay or not container then return end

    container:ClearChildren()

    -- 标题
    container:AddChild(UI.Label {
        text = "积分结算",
        fontSize = 14,
        fontColor = { 255, 220, 100, 255 },
        marginBottom = 4,
    })

    local windLabels = { "东(你)", "南", "西", "北" }
    for i = 1, 4 do
        local d = deltas[i] or 0
        local s = scores[i] or 0
        local deltaText, deltaColor
        if d > 0 then
            deltaText = "+" .. d
            deltaColor = { 100, 230, 120, 255 }
        elseif d < 0 then
            deltaText = tostring(d)
            deltaColor = { 255, 100, 100, 255 }
        else
            deltaText = "0"
            deltaColor = { 180, 180, 180, 200 }
        end

        container:AddChild(UI.Panel {
            flexDirection = "row",
            width = 180,
            justifyContent = "space-between",
            alignItems = "center",
            paddingVertical = 2,
            children = {
                UI.Label {
                    text = windLabels[i],
                    fontSize = 12,
                    fontColor = (i == 1) and { 255, 220, 100, 255 } or { 220, 220, 220, 255 },
                },
                UI.Label {
                    text = deltaText,
                    fontSize = 13,
                    fontColor = deltaColor,
                },
                UI.Label {
                    text = tostring(s),
                    fontSize = 12,
                    fontColor = { 255, 215, 80, 255 },
                },
            },
        })
    end

    overlay:SetVisible(true)
    container:SetStyle({ opacity = 0, scale = 0.8 })
    container:Animate({
        keyframes = {
            [0]   = { opacity = 0, scale = 0.8 },
            [0.15] = { opacity = 1, scale = 1.0 },
            [0.7] = { opacity = 1, scale = 1.0 },
            [1]   = { opacity = 0, scale = 0.95 },
        },
        duration = 2.5,
        easing = "easeInOut",
        fillMode = "forwards",
        onComplete = function()
            overlay:SetVisible(false)
        end,
    })
end

--- 添加操作日志条目
function GameUI.AddLogEntry(root, text, color)
    if not root then return end
    local logList = root:FindById("actionLogList")
    if not logList then return end

    logList:AddChild(UI.Label {
        text = text,
        fontSize = 9,
        fontColor = color or { 210, 210, 210, 210 },
    })

    local children = logList:GetChildren()
    while #children > 30 do
        children[1]:Remove()
        children = logList:GetChildren()
    end
end

--- 清空操作日志
function GameUI.ClearLog(root)
    if not root then return end
    local logList = root:FindById("actionLogList")
    if logList then
        logList:ClearChildren()
    end
end

--- 显示动作提示通知
function GameUI.ShowActionNotify(root, text)
    if not root then return end
    local panel = root:FindById("actionNotify")
    local label = root:FindById("actionNotifyText")
    if panel and label then
        label:SetText(text)
        panel:SetVisible(true)
    end
end

--- 隐藏动作提示通知
function GameUI.HideActionNotify(root)
    if not root then return end
    local panel = root:FindById("actionNotify")
    if panel then
        panel:SetVisible(false)
    end
end

--- 隐藏倒计时
function GameUI.HideTimer(root)
    if not root then return end
    local timerBar = root:FindById("timerBar")
    if timerBar then
        timerBar:SetVisible(false)
    end
end

function GameUI._GetActionColor(action)
    if action == Defs.ACTION.WIN then
        return { 200, 50, 50, 240 }
    elseif action == Defs.ACTION.KONG or action == Defs.ACTION.AN_KONG or action == Defs.ACTION.JIA_KONG then
        return { 190, 130, 10, 240 }
    elseif action == Defs.ACTION.PONG then
        return { 50, 120, 200, 240 }
    elseif action == Defs.ACTION.CHI then
        return { 50, 160, 80, 240 }
    end
    return { 80, 80, 80, 200 }
end

return GameUI
