-- ============================================================================
-- TileSet.lua - 牌组管理：创建、洗牌、发牌、排序
-- ============================================================================

local Defs = require("config.MahjongDefs")

local M = {}

--- 创建一副完整的136张麻将牌
---@return integer[]
function M.Create()
    local tiles = {}
    -- 万/条/筒 各 1-9, 每种4张
    for suit = 1, 3 do
        for value = 1, 9 do
            for _ = 1, 4 do
                tiles[#tiles + 1] = Defs.Encode(suit, value)
            end
        end
    end
    -- 风牌 东南西北, 每种4张
    for value = 1, 4 do
        for _ = 1, 4 do
            tiles[#tiles + 1] = Defs.Encode(Defs.SUIT.FENG, value)
        end
    end
    -- 箭牌 中发白, 每种4张
    for value = 1, 3 do
        for _ = 1, 4 do
            tiles[#tiles + 1] = Defs.Encode(Defs.SUIT.JIAN, value)
        end
    end
    return tiles
end

--- Fisher-Yates 洗牌
---@param tiles integer[]
function M.Shuffle(tiles)
    for i = #tiles, 2, -1 do
        local j = math.random(1, i)
        tiles[i], tiles[j] = tiles[j], tiles[i]
    end
end

--- 从牌墙摸一张牌
---@param wall integer[]
---@return integer|nil tile 摸到的牌，牌墙空则返回nil
function M.Draw(wall)
    if #wall == 0 then return nil end
    return table.remove(wall, 1)
end

--- 手牌排序（按花色和数值）
---@param hand integer[]
function M.Sort(hand)
    table.sort(hand, function(a, b)
        return a < b
    end)
end

--- 从手牌中移除指定牌
---@param hand integer[]
---@param tileCode integer
---@return boolean success
function M.RemoveFromHand(hand, tileCode)
    for i = 1, #hand do
        if hand[i] == tileCode then
            table.remove(hand, i)
            return true
        end
    end
    return false
end

--- 统计手牌中每种牌的数量
---@param hand integer[]
---@return table<integer, integer> counts
function M.CountTiles(hand)
    local counts = {}
    for _, code in ipairs(hand) do
        counts[code] = (counts[code] or 0) + 1
    end
    return counts
end

--- 深拷贝牌数组
---@param tiles integer[]
---@return integer[]
function M.Copy(tiles)
    local copy = {}
    for i = 1, #tiles do
        copy[i] = tiles[i]
    end
    return copy
end

return M
