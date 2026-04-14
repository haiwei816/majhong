-- ============================================================================
-- HandEval.lua - 手牌评估：胡牌检测、吃碰杠判断、番型计算
-- ============================================================================

local Defs = require("config.MahjongDefs")
local TileSet = require("game.TileSet")

local M = {}

-- ============================================================================
-- 胡牌检测
-- ============================================================================

--- 检查是否为胡牌（标准型：N面子+1对子）
---@param hand integer[] 手牌（含摸到/吃碰的牌，应为 3n+2 张）
---@return boolean
function M.CanWin(hand)
    if #hand % 3 ~= 2 then return false end
    local counts = TileSet.CountTiles(hand)
    return M._CheckStandardWin(counts) or M._CheckSevenPairs(counts, #hand)
end

--- 标准胡牌检测（递归拆解）
---@param counts table<integer,integer>
---@return boolean
function M._CheckStandardWin(counts)
    -- 尝试每种牌作为对子
    for code, cnt in pairs(counts) do
        if cnt >= 2 then
            counts[code] = cnt - 2
            if M._RemoveMelds(counts) then
                counts[code] = cnt
                return true
            end
            counts[code] = cnt
        end
    end
    return false
end

--- 递归移除面子（刻子+顺子）
---@param counts table<integer,integer>
---@return boolean
function M._RemoveMelds(counts)
    -- 找第一个数量>0的牌
    local firstCode = nil
    for code, cnt in pairs(counts) do
        if cnt > 0 then
            if firstCode == nil or code < firstCode then
                firstCode = code
            end
        end
    end
    -- 全部移除完毕 = 成功
    if firstCode == nil then return true end

    local suit, value = Defs.Decode(firstCode)
    local cnt = counts[firstCode]

    -- 尝试刻子
    if cnt >= 3 then
        counts[firstCode] = cnt - 3
        if M._RemoveMelds(counts) then
            counts[firstCode] = cnt
            return true
        end
        counts[firstCode] = cnt
    end

    -- 尝试顺子（仅数牌）
    if Defs.IsNumberTile(firstCode) and value <= 7 then
        local c2 = Defs.Encode(suit, value + 1)
        local c3 = Defs.Encode(suit, value + 2)
        if (counts[c2] or 0) > 0 and (counts[c3] or 0) > 0 then
            counts[firstCode] = cnt - 1
            counts[c2] = (counts[c2]) - 1
            counts[c3] = (counts[c3]) - 1
            if M._RemoveMelds(counts) then
                counts[firstCode] = cnt
                counts[c2] = (counts[c2]) + 1
                counts[c3] = (counts[c3]) + 1
                return true
            end
            counts[firstCode] = cnt
            counts[c2] = (counts[c2]) + 1
            counts[c3] = (counts[c3]) + 1
        end
    end

    return false
end

--- 七对子检测
---@param counts table<integer,integer>
---@param total integer
---@return boolean
function M._CheckSevenPairs(counts, total)
    if total ~= 14 then return false end
    local pairCount = 0
    for _, cnt in pairs(counts) do
        if cnt % 2 ~= 0 then return false end
        pairCount = pairCount + cnt / 2
    end
    return pairCount == 7
end

-- ============================================================================
-- 听牌检测
-- ============================================================================

--- 获取听牌列表
---@param hand integer[] 手牌（应为 3n+1 张，即出了一张后等待摸牌）
---@return integer[] 能胡的牌列表
function M.GetListening(hand)
    local result = {}
    -- 尝试添加每种可能的牌
    local allCodes = {}
    for suit = 1, 3 do
        for value = 1, 9 do
            allCodes[#allCodes + 1] = Defs.Encode(suit, value)
        end
    end
    for value = 1, 4 do
        allCodes[#allCodes + 1] = Defs.Encode(Defs.SUIT.FENG, value)
    end
    for value = 1, 3 do
        allCodes[#allCodes + 1] = Defs.Encode(Defs.SUIT.JIAN, value)
    end

    for _, code in ipairs(allCodes) do
        local testHand = TileSet.Copy(hand)
        testHand[#testHand + 1] = code
        if M.CanWin(testHand) then
            result[#result + 1] = code
        end
    end
    return result
end

-- ============================================================================
-- 吃碰杠判断
-- ============================================================================

--- 判断能否吃（仅上家的牌，数牌才行）
---@param hand integer[]
---@param tile integer
---@return table[] 可吃的组合列表 {{tile1, tile2, tile3}, ...}
function M.CanChi(hand, tile)
    if not Defs.IsNumberTile(tile) then return {} end
    local suit, value = Defs.Decode(tile)
    local counts = TileSet.CountTiles(hand)
    local results = {}

    -- tile 作左：需要 tile+1, tile+2
    if value <= 7 then
        local c2 = Defs.Encode(suit, value + 1)
        local c3 = Defs.Encode(suit, value + 2)
        if (counts[c2] or 0) > 0 and (counts[c3] or 0) > 0 then
            results[#results + 1] = { tile, c2, c3 }
        end
    end
    -- tile 作中：需要 tile-1, tile+1
    if value >= 2 and value <= 8 then
        local c1 = Defs.Encode(suit, value - 1)
        local c3 = Defs.Encode(suit, value + 1)
        if (counts[c1] or 0) > 0 and (counts[c3] or 0) > 0 then
            results[#results + 1] = { c1, tile, c3 }
        end
    end
    -- tile 作右：需要 tile-2, tile-1
    if value >= 3 then
        local c1 = Defs.Encode(suit, value - 2)
        local c2 = Defs.Encode(suit, value - 1)
        if (counts[c1] or 0) > 0 and (counts[c2] or 0) > 0 then
            results[#results + 1] = { c1, c2, tile }
        end
    end
    return results
end

--- 判断能否碰
---@param hand integer[]
---@param tile integer
---@return boolean
function M.CanPong(hand, tile)
    local count = 0
    for _, code in ipairs(hand) do
        if code == tile then count = count + 1 end
    end
    return count >= 2
end

--- 判断能否明杠（手里有3张相同的牌）
---@param hand integer[]
---@param tile integer
---@return boolean
function M.CanMingKong(hand, tile)
    local count = 0
    for _, code in ipairs(hand) do
        if code == tile then count = count + 1 end
    end
    return count >= 3
end

--- 判断能否暗杠（手里有4张相同的牌）
---@param hand integer[]
---@return integer[] 可暗杠的牌列表
function M.CanAnKong(hand)
    local counts = TileSet.CountTiles(hand)
    local result = {}
    for code, cnt in pairs(counts) do
        if cnt == 4 then
            result[#result + 1] = code
        end
    end
    return result
end

--- 判断能否加杠（已碰的牌，手里再摸到一张）
---@param hand integer[]
---@param melds table[] 已有的副露
---@return integer[] 可加杠的牌列表
function M.CanJiaKong(hand, melds)
    local result = {}
    local handCounts = TileSet.CountTiles(hand)
    for _, meld in ipairs(melds) do
        if meld.type == Defs.MELD.PONG then
            local code = meld.tiles[1]
            if (handCounts[code] or 0) > 0 then
                result[#result + 1] = code
            end
        end
    end
    return result
end

--- 检测摸牌后的自摸胡
---@param hand integer[]
---@return boolean
function M.CanZiMo(hand)
    return M.CanWin(hand)
end

-- ============================================================================
-- 番型计算（简化版）
-- ============================================================================

--- 计算番数
---@param hand integer[] 手牌
---@param melds table[] 副露
---@param winTile integer 胡的那张牌
---@param isZiMo boolean 是否自摸
---@return table[] 番型列表 {{name, value}, ...}
---@return integer totalScore
function M.CalcScore(hand, melds, winTile, isZiMo)
    local fans = {}
    local allTiles = TileSet.Copy(hand)
    for _, meld in ipairs(melds) do
        for _, t in ipairs(meld.tiles) do
            allTiles[#allTiles + 1] = t
        end
    end
    local counts = TileSet.CountTiles(allTiles)

    -- 自摸
    if isZiMo then
        fans[#fans + 1] = Defs.FAN.ZI_MO
    end

    -- 碰碰胡（全部是刻子/杠+一对）
    if M._IsPongPong(hand, melds) then
        fans[#fans + 1] = Defs.FAN.PONG_PONG
    end

    -- 清一色
    if M._IsQingYiSe(allTiles) then
        fans[#fans + 1] = Defs.FAN.QING_YI_SE
    -- 混一色
    elseif M._IsHunYiSe(allTiles) then
        fans[#fans + 1] = Defs.FAN.HUN_YI_SE
    end

    -- 七对子
    if #melds == 0 and M._CheckSevenPairs(TileSet.CountTiles(hand), #hand) then
        fans[#fans + 1] = Defs.FAN.QI_DUI
    end

    -- 字一色
    if M._IsZiYiSe(allTiles) then
        fans[#fans + 1] = Defs.FAN.ZI_YI_SE
    end

    -- 平胡（兜底）
    if #fans == 0 or (not isZiMo and #fans == 0) then
        fans[#fans + 1] = Defs.FAN.PING_HU
    end

    -- 计算总分
    local totalFan = 0
    for _, fan in ipairs(fans) do
        totalFan = totalFan + fan.value
    end
    local totalScore = Defs.BASE_SCORE * totalFan

    return fans, totalScore
end

--- 判断碰碰胡
function M._IsPongPong(hand, melds)
    -- 副露必须全是碰或杠
    for _, meld in ipairs(melds) do
        if meld.type == Defs.MELD.CHI then return false end
    end
    -- 手牌部分必须是对子+刻子
    local counts = TileSet.CountTiles(hand)
    local pairFound = false
    for _, cnt in pairs(counts) do
        if cnt == 1 then return false end
        if cnt == 2 then
            if pairFound then return false end
            pairFound = true
        end
        -- cnt == 3 是刻子，OK
    end
    return true
end

--- 判断清一色
function M._IsQingYiSe(tiles)
    if #tiles == 0 then return false end
    local firstSuit = math.floor(tiles[1] / 100)
    if firstSuit > 3 then return false end
    for i = 2, #tiles do
        if math.floor(tiles[i] / 100) ~= firstSuit then return false end
    end
    return true
end

--- 判断混一色
function M._IsHunYiSe(tiles)
    local numSuit = nil
    for _, code in ipairs(tiles) do
        local suit = math.floor(code / 100)
        if suit <= 3 then
            if numSuit == nil then
                numSuit = suit
            elseif numSuit ~= suit then
                return false
            end
        end
    end
    return numSuit ~= nil
end

--- 判断字一色
function M._IsZiYiSe(tiles)
    for _, code in ipairs(tiles) do
        if Defs.IsNumberTile(code) then return false end
    end
    return true
end

return M
