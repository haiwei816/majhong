-- ============================================================================
-- MahjongDefs.lua - 麻将牌定义、常量、枚举
-- ============================================================================

local M = {}

-- ============================================================================
-- 花色定义
-- ============================================================================
M.SUIT = {
    WAN  = 1,   -- 万
    TIAO = 2,   -- 条
    TONG = 3,   -- 筒
    FENG = 4,   -- 风
    JIAN = 5,   -- 箭（中发白）
}

-- 花色中文名
M.SUIT_NAME = {
    [1] = "万", [2] = "条", [3] = "筒", [4] = "风", [5] = "箭",
}

-- 风牌值
M.FENG_DONG = 1  -- 东
M.FENG_NAN  = 2  -- 南
M.FENG_XI   = 3  -- 西
M.FENG_BEI  = 4  -- 北

-- 箭牌值
M.JIAN_ZHONG = 1  -- 中
M.JIAN_FA    = 2  -- 发
M.JIAN_BAI   = 3  -- 白

-- 风牌名
M.FENG_NAME = { [1] = "东", [2] = "南", [3] = "西", [4] = "北" }

-- 箭牌名
M.JIAN_NAME = { [1] = "中", [2] = "发", [3] = "白" }

-- 数牌中文
M.NUM_NAME = { "一", "二", "三", "四", "五", "六", "七", "八", "九" }

-- ============================================================================
-- 牌编码：suit * 100 + value
-- 万: 101-109, 条: 201-209, 筒: 301-309, 风: 401-404, 箭: 501-503
-- ============================================================================

--- 编码一张牌
---@param suit integer
---@param value integer
---@return integer
function M.Encode(suit, value)
    return suit * 100 + value
end

--- 解码一张牌
---@param code integer
---@return integer suit, integer value
function M.Decode(code)
    return math.floor(code / 100), code % 100
end

--- 判断是否为数牌（万/条/筒）
---@param code integer
---@return boolean
function M.IsNumberTile(code)
    local suit = math.floor(code / 100)
    return suit >= 1 and suit <= 3
end

--- 判断是否为字牌（风/箭）
---@param code integer
---@return boolean
function M.IsHonorTile(code)
    local suit = math.floor(code / 100)
    return suit >= 4
end

--- 获取牌的显示名称
---@param code integer
---@return string
function M.GetTileName(code)
    local suit, value = M.Decode(code)
    if suit == M.SUIT.WAN then
        return M.NUM_NAME[value] .. "万"
    elseif suit == M.SUIT.TIAO then
        return M.NUM_NAME[value] .. "条"
    elseif suit == M.SUIT.TONG then
        return M.NUM_NAME[value] .. "筒"
    elseif suit == M.SUIT.FENG then
        return M.FENG_NAME[value] or "?"
    elseif suit == M.SUIT.JIAN then
        return M.JIAN_NAME[value] or "?"
    end
    return "?"
end

--- 获取牌的短显示（用于牌面绘制）
---@param code integer
---@return string text, string suitLabel
function M.GetTileDisplay(code)
    local suit, value = M.Decode(code)
    if suit == M.SUIT.WAN then
        return M.NUM_NAME[value], "万"
    elseif suit == M.SUIT.TIAO then
        return tostring(value), "条"
    elseif suit == M.SUIT.TONG then
        return tostring(value), "筒"
    elseif suit == M.SUIT.FENG then
        return M.FENG_NAME[value] or "?", ""
    elseif suit == M.SUIT.JIAN then
        return M.JIAN_NAME[value] or "?", ""
    end
    return "?", ""
end

--- 获取牌花色的颜色 {r, g, b, a}
---@param code integer
---@return table
function M.GetTileColor(code)
    local suit = math.floor(code / 100)
    if suit == M.SUIT.WAN then
        return { 200, 30, 30, 255 }     -- 红色
    elseif suit == M.SUIT.TIAO then
        return { 20, 140, 50, 255 }     -- 绿色
    elseif suit == M.SUIT.TONG then
        return { 30, 80, 180, 255 }     -- 蓝色
    elseif suit == M.SUIT.FENG then
        return { 40, 40, 40, 255 }      -- 黑色
    elseif suit == M.SUIT.JIAN then
        local _, value = M.Decode(code)
        if value == M.JIAN_ZHONG then
            return { 200, 30, 30, 255 } -- 中=红
        elseif value == M.JIAN_FA then
            return { 20, 140, 50, 255 } -- 发=绿
        else
            return { 80, 80, 160, 255 } -- 白=蓝灰
        end
    end
    return { 40, 40, 40, 255 }
end

-- ============================================================================
-- 游戏状态枚举
-- ============================================================================
M.STATE = {
    WAITING     = 0,    -- 等待开始
    DEALING     = 1,    -- 发牌中
    PLAYER_TURN = 2,    -- 玩家回合（摸牌后等待出牌）
    CLAIMING    = 3,    -- 等待吃碰杠胡响应
    ROUND_END   = 4,    -- 一局结束
}

-- ============================================================================
-- 玩家动作枚举
-- ============================================================================
M.ACTION = {
    PASS    = 0,    -- 过
    CHI     = 1,    -- 吃
    PONG    = 2,    -- 碰
    KONG    = 3,    -- 杠
    WIN     = 4,    -- 胡
    DRAW    = 5,    -- 摸牌
    DISCARD = 6,    -- 出牌
    AN_KONG = 7,    -- 暗杠
    JIA_KONG = 8,   -- 加杠
}

-- 动作优先级（数值越大优先级越高）
M.ACTION_PRIORITY = {
    [M.ACTION.PASS]    = 0,
    [M.ACTION.CHI]     = 1,
    [M.ACTION.PONG]    = 2,
    [M.ACTION.KONG]    = 3,
    [M.ACTION.AN_KONG] = 3,
    [M.ACTION.JIA_KONG]= 3,
    [M.ACTION.WIN]     = 10,
}

-- 动作中文名
M.ACTION_NAME = {
    [M.ACTION.PASS]     = "过",
    [M.ACTION.CHI]      = "吃",
    [M.ACTION.PONG]     = "碰",
    [M.ACTION.KONG]     = "杠",
    [M.ACTION.WIN]      = "胡",
    [M.ACTION.DRAW]     = "摸",
    [M.ACTION.DISCARD]  = "出",
    [M.ACTION.AN_KONG]  = "暗杠",
    [M.ACTION.JIA_KONG] = "加杠",
}

-- ============================================================================
-- 副露类型
-- ============================================================================
M.MELD = {
    CHI      = 1,   -- 吃（顺子）
    PONG     = 2,   -- 碰（刻子）
    MING_KONG = 3,  -- 明杠
    AN_KONG  = 4,   -- 暗杠
    JIA_KONG = 5,   -- 加杠
}

-- ============================================================================
-- 网络事件名（多人模式）
-- ============================================================================
M.EVENTS = {
    CLIENT_READY      = "ClientReady",
    GAME_START        = "GameStart",
    GAME_STATE_UPDATE = "GameStateUpdate",
    HAND_UPDATE       = "HandUpdate",
    ACTION_PROMPT     = "ActionPrompt",
    DISCARD_TILE      = "DiscardTile",
    DECLARE_ACTION    = "DeclareAction",
    ROUND_END         = "RoundEnd",
    TURN_CHANGE       = "TurnChange",
    TILE_DRAWN        = "TileDrawn",
}

-- ============================================================================
-- 游戏配置
-- ============================================================================
M.CONFIG = {
    PLAYER_COUNT   = 4,
    HAND_SIZE      = 13,
    TOTAL_TILES    = 136,
    AI_THINK_MIN   = 2.0,   -- AI最短思考时间（秒）
    AI_THINK_MAX   = 3.0,   -- AI最长思考时间（秒）
}

-- ============================================================================
-- 番型定义
-- ============================================================================
M.FAN = {
    PING_HU     = { name = "平胡",     value = 1 },
    ZI_MO       = { name = "自摸",     value = 1 },
    PONG_PONG   = { name = "碰碰胡",   value = 2 },
    QING_YI_SE  = { name = "清一色",   value = 4 },
    HUN_YI_SE   = { name = "混一色",   value = 2 },
    QI_DUI      = { name = "七对子",   value = 4 },
    DA_SI_XI    = { name = "大四喜",   value = 8 },
    XIAO_SI_XI  = { name = "小四喜",   value = 6 },
    ZI_YI_SE    = { name = "字一色",   value = 8 },
    QING_LONG   = { name = "一条龙",   value = 2 },
}

M.BASE_SCORE = 8  -- 基础底分

return M
