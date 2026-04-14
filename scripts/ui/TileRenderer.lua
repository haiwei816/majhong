-- ============================================================================
-- TileRenderer.lua - 麻将牌面绘制（UI Widget 自定义扩展）
-- ============================================================================

local UI = require("urhox-libs/UI")
local Defs = require("config.MahjongDefs")

local TileRenderer = {}

-- 牌的基准尺寸（CSS像素）
TileRenderer.TILE_W = 36
TileRenderer.TILE_H = 50
TileRenderer.TILE_GAP = 2
TileRenderer.TILE_SMALL_W = 28
TileRenderer.TILE_SMALL_H = 38
TileRenderer.TILE_MINI_W = 22
TileRenderer.TILE_MINI_H = 12

-- ============================================================================
-- 麻将牌 Widget
-- ============================================================================

local TileWidget = UI.Widget:Extend("TileWidget")

function TileWidget:Init(props)
    props = props or {}
    props.width = props.width or TileRenderer.TILE_W
    props.height = props.height or TileRenderer.TILE_H
    props.borderRadius = props.borderRadius or 5

    UI.Widget.Init(self, props)

    self.tileCode_ = props.tileCode or 0
    self.faceUp_ = (props.faceUp ~= false)
    self.selected_ = props.selected or false
    self.highlighted_ = props.highlighted or false
    self.small_ = props.small or false
    self.mini_ = props.mini or false
    self.onTileClick_ = props.onTileClick
end

function TileWidget:SetTileCode(code)
    self.tileCode_ = code
    self:MarkDirty()
end

function TileWidget:SetFaceUp(faceUp)
    self.faceUp_ = faceUp
    self:MarkDirty()
end

function TileWidget:SetSelected(selected)
    self.selected_ = selected
    self:MarkDirty()
end

function TileWidget:SetHighlighted(hl)
    self.highlighted_ = hl
    self:MarkDirty()
end

function TileWidget:OnClick(event)
    if self.onTileClick_ then
        self.onTileClick_(self.tileCode_)
    end
end

function TileWidget:Render(nvg)
    local l = self:GetAbsoluteLayout()
    local x, y, w, h = l.x, l.y, l.w, l.h

    -- mini 牌（侧面玩家竖排小条）
    if self.mini_ then
        local mr = 2
        -- 阴影
        nvgBeginPath(nvg)
        nvgRoundedRect(nvg, x + 0.5, y + 0.5, w, h, mr)
        nvgFillColor(nvg, nvgRGBA(0, 0, 0, 30))
        nvgFill(nvg)
        -- 主体
        nvgBeginPath(nvg)
        nvgRoundedRect(nvg, x, y, w, h, mr)
        local topG = nvgRGBA(25, 140, 85, 255)
        local botG = nvgRGBA(10, 90, 50, 255)
        local grad = nvgLinearGradient(nvg, x, y, x, y + h, topG, botG)
        nvgFillPaint(nvg, grad)
        nvgFill(nvg)
        -- 高光
        nvgBeginPath(nvg)
        nvgRoundedRect(nvg, x + 1, y + 1, w - 2, 4, mr)
        nvgFillColor(nvg, nvgRGBA(255, 255, 255, 30))
        nvgFill(nvg)
        -- 边框
        nvgBeginPath(nvg)
        nvgRoundedRect(nvg, x, y, w, h, mr)
        nvgStrokeWidth(nvg, 0.5)
        nvgStrokeColor(nvg, nvgRGBA(0, 80, 45, 180))
        nvgStroke(nvg)
        return
    end

    local r = 5

    -- 选中时上移
    if self.selected_ then
        y = y - 8
    end

    if self.faceUp_ then
        -- ====== 正面牌：3D 立体效果 ======

        -- 1) 外阴影（投影）
        nvgBeginPath(nvg)
        nvgRoundedRect(nvg, x + 1, y + 2, w, h, r)
        nvgFillColor(nvg, nvgRGBA(0, 0, 0, 50))
        nvgFill(nvg)

        -- 选中时金色发光
        if self.selected_ then
            nvgBeginPath(nvg)
            nvgRoundedRect(nvg, x - 2, y - 2, w + 4, h + 4, r + 2)
            nvgFillColor(nvg, nvgRGBA(255, 200, 50, 60))
            nvgFill(nvg)
        end

        -- 2) 牌主体：象牙白渐变（顶亮底暗）
        nvgBeginPath(nvg)
        nvgRoundedRect(nvg, x, y, w, h, r)
        local topColor, botColor
        if self.highlighted_ then
            topColor = nvgRGBA(255, 255, 220, 255)
            botColor = nvgRGBA(245, 240, 200, 255)
        else
            topColor = nvgRGBA(255, 254, 248, 255)
            botColor = nvgRGBA(235, 230, 215, 255)
        end
        local grad = nvgLinearGradient(nvg, x, y, x, y + h, topColor, botColor)
        nvgFillPaint(nvg, grad)
        nvgFill(nvg)

        -- 3) 上边缘内高光线
        nvgBeginPath(nvg)
        nvgRoundedRect(nvg, x + 1, y + 1, w - 2, h * 0.35, r - 1)
        nvgFillColor(nvg, nvgRGBA(255, 255, 255, 90))
        nvgFill(nvg)

        -- 4) 边框：顶浅底深
        nvgBeginPath(nvg)
        nvgRoundedRect(nvg, x, y, w, h, r)
        nvgStrokeWidth(nvg, 1.0)
        if self.selected_ then
            nvgStrokeColor(nvg, nvgRGBA(255, 190, 40, 255))
        else
            nvgStrokeColor(nvg, nvgRGBA(190, 180, 160, 180))
        end
        nvgStroke(nvg)

        -- 底部深色边线（厚度感）
        nvgBeginPath(nvg)
        nvgMoveTo(nvg, x + r, y + h)
        nvgLineTo(nvg, x + w - r, y + h)
        nvgStrokeWidth(nvg, 1.5)
        nvgStrokeColor(nvg, nvgRGBA(160, 150, 130, 200))
        nvgStroke(nvg)

        -- 5) 牌面文字
        if self.tileCode_ > 0 then
            local text, suitLabel = Defs.GetTileDisplay(self.tileCode_)
            local color = Defs.GetTileColor(self.tileCode_)

            -- 文字阴影
            nvgFontFace(nvg, "sans")
            nvgTextAlign(nvg, NVG_ALIGN_CENTER + NVG_ALIGN_MIDDLE)

            local mainSize = self.small_ and 14 or 18

            if suitLabel ~= "" then
                -- 数牌：数字+花色
                -- 阴影
                nvgFontSize(nvg, mainSize)
                nvgFillColor(nvg, nvgRGBA(0, 0, 0, 25))
                nvgText(nvg, x + w / 2 + 0.5, y + h * 0.38 + 0.5, text)
                -- 主色
                nvgFillColor(nvg, nvgRGBA(color[1], color[2], color[3], color[4]))
                nvgText(nvg, x + w / 2, y + h * 0.38, text)
                -- 花色
                nvgFontSize(nvg, self.small_ and 10 or 13)
                nvgFillColor(nvg, nvgRGBA(color[1], color[2], color[3], 200))
                nvgText(nvg, x + w / 2, y + h * 0.68, suitLabel)
            else
                -- 字牌：居中
                nvgFontSize(nvg, self.small_ and 16 or 20)
                nvgFillColor(nvg, nvgRGBA(0, 0, 0, 25))
                nvgText(nvg, x + w / 2 + 0.5, y + h * 0.5 + 0.5, text)
                nvgFillColor(nvg, nvgRGBA(color[1], color[2], color[3], color[4]))
                nvgText(nvg, x + w / 2, y + h * 0.5, text)
            end
        end
    else
        -- ====== 背面牌：深绿立体效果 ======

        -- 外阴影
        nvgBeginPath(nvg)
        nvgRoundedRect(nvg, x + 1, y + 2, w, h, r)
        nvgFillColor(nvg, nvgRGBA(0, 0, 0, 45))
        nvgFill(nvg)

        -- 主体渐变（深绿）
        nvgBeginPath(nvg)
        nvgRoundedRect(nvg, x, y, w, h, r)
        local topG = nvgRGBA(20, 130, 80, 255)
        local botG = nvgRGBA(5, 80, 45, 255)
        local gradB = nvgLinearGradient(nvg, x, y, x, y + h, topG, botG)
        nvgFillPaint(nvg, gradB)
        nvgFill(nvg)

        -- 上边缘高光
        nvgBeginPath(nvg)
        nvgRoundedRect(nvg, x + 1, y + 1, w - 2, h * 0.3, r - 1)
        nvgFillColor(nvg, nvgRGBA(255, 255, 255, 35))
        nvgFill(nvg)

        -- 边框
        nvgBeginPath(nvg)
        nvgRoundedRect(nvg, x, y, w, h, r)
        nvgStrokeWidth(nvg, 1.0)
        nvgStrokeColor(nvg, nvgRGBA(0, 90, 50, 200))
        nvgStroke(nvg)

        -- 内部菱形花纹
        local cx, cy = x + w / 2, y + h / 2
        local dw = (w - 10) / 2
        local dh = (h - 10) / 2
        nvgBeginPath(nvg)
        nvgMoveTo(nvg, cx, cy - dh)
        nvgLineTo(nvg, cx + dw, cy)
        nvgLineTo(nvg, cx, cy + dh)
        nvgLineTo(nvg, cx - dw, cy)
        nvgClosePath(nvg)
        nvgStrokeWidth(nvg, 1.0)
        nvgStrokeColor(nvg, nvgRGBA(40, 180, 110, 120))
        nvgStroke(nvg)

        -- 内菱形填充
        nvgFillColor(nvg, nvgRGBA(30, 160, 95, 30))
        nvgFill(nvg)
    end
end

-- ============================================================================
-- 工厂方法
-- ============================================================================

--- 创建一张牌的 Widget
---@param code integer 牌编码
---@param opts? table 额外参数
---@return table widget
function TileRenderer.CreateTile(code, opts)
    opts = opts or {}
    local w, h
    if opts.mini then
        w = TileRenderer.TILE_MINI_W
        h = TileRenderer.TILE_MINI_H
    elseif opts.small then
        w = TileRenderer.TILE_SMALL_W
        h = TileRenderer.TILE_SMALL_H
    else
        w = TileRenderer.TILE_W
        h = TileRenderer.TILE_H
    end
    return TileWidget {
        tileCode = code,
        faceUp = opts.faceUp ~= false,
        selected = opts.selected or false,
        highlighted = opts.highlighted or false,
        small = opts.small or false,
        mini = opts.mini or false,
        width = w,
        height = h,
        onTileClick = opts.onTileClick,
    }
end

--- 创建手牌区面板（一排牌）
---@param hand integer[] 手牌编码列表
---@param opts? table { selectedTile, onTileClick, faceUp, small }
---@return table panel
function TileRenderer.CreateHandPanel(hand, opts)
    opts = opts or {}
    local children = {}
    for _, code in ipairs(hand) do
        children[#children + 1] = TileRenderer.CreateTile(code, {
            faceUp = opts.faceUp ~= false,
            selected = (opts.selectedTile == code),
            small = opts.small or false,
            onTileClick = opts.onTileClick,
        })
    end

    return UI.Panel {
        flexDirection = "row",
        justifyContent = "center",
        alignItems = "flex-end",
        gap = TileRenderer.TILE_GAP,
        flexWrap = "wrap",
        children = children,
    }
end

--- 创建副露面板
---@param melds table[] 副露列表
---@return table panel
function TileRenderer.CreateMeldsPanel(melds)
    local children = {}
    for _, meld in ipairs(melds) do
        local meldChildren = {}
        for _, code in ipairs(meld.tiles) do
            local faceUp = true
            if meld.type == Defs.MELD.AN_KONG then
                faceUp = false
            end
            meldChildren[#meldChildren + 1] = TileRenderer.CreateTile(code, {
                faceUp = faceUp,
                small = true,
            })
        end
        children[#children + 1] = UI.Panel {
            flexDirection = "row",
            gap = 1,
            marginRight = 6,
            children = meldChildren,
        }
    end

    return UI.Panel {
        flexDirection = "row",
        alignItems = "flex-end",
        children = children,
    }
end

--- 创建出牌区面板（打出的牌，网格排列）
---@param discards integer[] 出牌列表
---@return table panel
function TileRenderer.CreateDiscardsPanel(discards)
    local children = {}
    for _, code in ipairs(discards) do
        children[#children + 1] = TileRenderer.CreateTile(code, {
            small = true,
            faceUp = true,
        })
    end

    return UI.Panel {
        flexDirection = "row",
        flexWrap = "wrap",
        gap = 1,
        maxWidth = 200,
        children = children,
    }
end

return TileRenderer
