-- ============================================================================
-- TenpaiHintUI.lua - 听牌提示面板
-- 玩家回合时在右侧显示「打X → 听Y Z（共N张）」
-- ============================================================================

local UI = require("urhox-libs/UI")
local Defs = require("config.MahjongDefs")
local TileRenderer = require("ui.TileRenderer")
local TileAnalysis = require("game.TileAnalysis")

local TenpaiHintUI = {}

local MAX_SHOW = 3  -- 最多显示几条建议

--- 创建听牌提示面板（嵌入右侧区域，默认隐藏）
---@return table panel
function TenpaiHintUI.Create()
    return UI.Panel {
        id = "tenpaiHintPanel",
        width = "100%",
        flexDirection = "column",
        alignItems = "center",
        visible = false,
        gap = 4,
        marginTop = 8,
        paddingVertical = 6,
        paddingHorizontal = 4,
        backgroundColor = { 0, 0, 0, 120 },
        borderRadius = 8,
        children = {
            UI.Label {
                id = "tenpaiTitle",
                text = "听牌",
                fontSize = 12,
                fontColor = { 255, 220, 100, 255 },
            },
            UI.Panel {
                id = "tenpaiWaitsContainer",
                flexDirection = "column",
                gap = 4,
                alignItems = "center",
                width = "100%",
            },
        },
    }
end

--- 更新听牌提示
---@param root table 游戏 UI 根元素
---@param snapshot table GameLogic:GetSnapshot()
function TenpaiHintUI.Update(root, snapshot)
    local panel = root:FindById("tenpaiHintPanel")
    local container = root:FindById("tenpaiWaitsContainer")
    if not panel or not container then return end

    -- 仅玩家1回合且处于 PLAYER_TURN 状态时显示
    local isMyTurn = (snapshot.currentPlayer == 1
        and snapshot.state == Defs.STATE.PLAYER_TURN)

    if not isMyTurn then
        panel:SetVisible(false)
        return
    end

    local results, isTenpai = TileAnalysis.AnalyzeTenpai(snapshot)
    if not isTenpai or #results == 0 then
        panel:SetVisible(false)
        return
    end

    panel:SetVisible(true)
    container:ClearChildren()

    -- 显示前 MAX_SHOW 条（已按总听牌数降序排列）
    local showCount = math.min(#results, MAX_SHOW)
    for i = 1, showCount do
        container:AddChild(TenpaiHintUI._CreateWaitEntry(results[i]))
    end
end

--- 创建单条听牌建议：「打 [牌] → 听 [牌1]N张 ...」
---@param entry table {discard, waits, waitCounts, totalWaits}
---@return table widget
function TenpaiHintUI._CreateWaitEntry(entry)
    -- 顶部行：打 [牌面] 听 N 张
    local headerChildren = {
        UI.Label {
            text = "打",
            fontSize = 10,
            fontColor = { 255, 180, 180, 230 },
        },
        TileRenderer.CreateTile(entry.discard, {
            faceUp = true,
            small = true,
        }),
        UI.Label {
            text = "听" .. entry.totalWaits .. "张",
            fontSize = 10,
            fontColor = { 100, 255, 100, 255 },
        },
    }

    -- 等待牌列表
    local waitChildren = {}
    for _, waitCode in ipairs(entry.waits) do
        local rem = entry.waitCounts[waitCode] or 0
        waitChildren[#waitChildren + 1] = UI.Panel {
            alignItems = "center",
            children = {
                TileRenderer.CreateTile(waitCode, {
                    faceUp = true,
                    small = true,
                }),
                UI.Label {
                    text = rem .. "张",
                    fontSize = 9,
                    fontColor = { 200, 255, 200, 220 },
                },
            },
        }
    end

    return UI.Panel {
        backgroundColor = { 0, 0, 0, 100 },
        borderRadius = 6,
        padding = 4,
        gap = 3,
        alignItems = "center",
        width = "100%",
        children = {
            -- 打 X 听 N 张
            UI.Panel {
                flexDirection = "row",
                alignItems = "center",
                gap = 3,
                children = headerChildren,
            },
            -- 听牌列表
            UI.Panel {
                flexDirection = "row",
                flexWrap = "wrap",
                gap = 2,
                justifyContent = "center",
                children = waitChildren,
            },
        },
    }
end

return TenpaiHintUI
