-- ============================================================================
-- TileTrackerUI.lua - 记牌器浮层 UI
-- 显示 34 种牌各剩余多少张（按花色分 5 行）
-- ============================================================================

local UI = require("urhox-libs/UI")
local Defs = require("config.MahjongDefs")
local TileRenderer = require("ui.TileRenderer")
local TileAnalysis = require("game.TileAnalysis")

local TileTrackerUI = {}

-- 花色分组配置
local SUIT_GROUPS = {
    { suit = 1, label = "万", count = 9 },
    { suit = 2, label = "条", count = 9 },
    { suit = 3, label = "筒", count = 9 },
    { suit = 4, label = "风", count = 4 },
    { suit = 5, label = "箭", count = 3 },
}

--- 创建记牌器浮层面板（默认隐藏）
---@return table panel
function TileTrackerUI.Create()
    return UI.Panel {
        id = "tileTrackerPanel",
        position = "absolute",
        top = 70,
        left = 10,
        width = 330,
        padding = 10,
        backgroundColor = { 0, 0, 0, 210 },
        borderRadius = 10,
        borderWidth = 1,
        borderColor = { 100, 180, 120, 180 },
        visible = false,
        gap = 6,
        children = {
            UI.Label {
                text = "记牌器",
                fontSize = 14,
                fontColor = { 255, 220, 100, 255 },
                alignSelf = "center",
                marginBottom = 2,
            },
            -- 各行内容由 Update 填充
            UI.Panel { id = "trackerRows", gap = 4 },
        },
    }
end

--- 更新记牌器内容
---@param root table 游戏 UI 根元素
---@param snapshot table GameLogic:GetSnapshot()
function TileTrackerUI.Update(root, snapshot)
    local panel = root:FindById("tileTrackerPanel")
    if not panel then return end
    -- 不可见时跳过更新（节省性能）
    -- 但第一次打开需要填充，所以检查 visible 属性
    if not panel.visible then return end

    local container = root:FindById("trackerRows")
    if not container then return end
    container:ClearChildren()

    local played = TileAnalysis.CalcPlayedTiles(snapshot)

    for _, group in ipairs(SUIT_GROUPS) do
        local rowChildren = {}

        -- 花色标签
        rowChildren[#rowChildren + 1] = UI.Label {
            text = group.label,
            fontSize = 12,
            fontColor = { 180, 200, 180, 220 },
            width = 22,
        }

        -- 每种牌一个小格子
        for value = 1, group.count do
            local code = Defs.Encode(group.suit, value)
            local cnt = played[code] or 0
            rowChildren[#rowChildren + 1] = TileTrackerUI._CreateTileCell(code, cnt)
        end

        container:AddChild(UI.Panel {
            flexDirection = "row",
            alignItems = "center",
            gap = 2,
        children = rowChildren,
        })
    end
end

--- 创建单个牌格（小牌面 + 已打出数字）
---@param code integer 牌编码
---@param cnt integer 已打出数量
---@return table widget
function TileTrackerUI._CreateTileCell(code, cnt)
    local dimmed = (cnt == 0)

    return UI.Panel {
        width = 30,
        alignItems = "center",
        gap = 1,
        opacity = dimmed and 0.4 or 1.0,
        children = {
            TileRenderer.CreateTile(code, {
                faceUp = true,
                small = true,
            }),
            UI.Label {
                text = tostring(cnt),
                fontSize = 11,
                fontColor = (cnt >= 4)
                    and { 255, 80, 80, 220 }   -- 全部打出，红色警示
                    or  (cnt > 0)
                    and { 255, 220, 100, 255 }  -- 有打出，黄色
                    or  { 150, 150, 150, 180 }, -- 0张，灰色
            },
        },
    }
end

return TileTrackerUI
