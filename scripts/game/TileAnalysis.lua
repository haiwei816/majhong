-- ============================================================================
-- TileAnalysis.lua - 记牌器 & 听牌分析计算模块
-- ============================================================================

local Defs = require("config.MahjongDefs")
local TileSet = require("game.TileSet")
local HandEval = require("game.HandEval")

local M = {}

--- 获取全部 34 种牌的编码（按花色分组、有序）
---@return integer[]
function M.GetAllTileCodes()
    local codes = {}
    -- 万1-9, 条1-9, 筒1-9
    for suit = 1, 3 do
        for value = 1, 9 do
            codes[#codes + 1] = Defs.Encode(suit, value)
        end
    end
    -- 风1-4（东南西北）
    for value = 1, 4 do
        codes[#codes + 1] = Defs.Encode(Defs.SUIT.FENG, value)
    end
    -- 箭1-3（中发白）
    for value = 1, 3 do
        codes[#codes + 1] = Defs.Encode(Defs.SUIT.JIAN, value)
    end
    return codes
end

--- 从玩家1视角计算每种牌的剩余数量
--- 可见牌 = 玩家1手牌 + 全部弃牌 + 全部副露
---@param snapshot table GameLogic:GetSnapshot()
---@return table<integer,integer> {tileCode -> remaining(0~4)}
function M.CalcRemainingTiles(snapshot)
    -- 每种牌初始 4 张
    local remaining = {}
    local allCodes = M.GetAllTileCodes()
    for _, code in ipairs(allCodes) do
        remaining[code] = 4
    end

    -- 减去玩家1手牌
    local p1 = snapshot.players[1]
    if p1 then
        for _, code in ipairs(p1.hand) do
            remaining[code] = (remaining[code] or 0) - 1
        end
    end

    -- 减去全部4家弃牌（公开信息）
    for i = 1, 4 do
        local p = snapshot.players[i]
        if p then
            for _, code in ipairs(p.discards) do
                remaining[code] = (remaining[code] or 0) - 1
            end
        end
    end

    -- 减去全部4家副露（公开信息）
    for i = 1, 4 do
        local p = snapshot.players[i]
        if p then
            for _, meld in ipairs(p.melds) do
                for _, code in ipairs(meld.tiles) do
                    remaining[code] = (remaining[code] or 0) - 1
                end
            end
        end
    end

    -- 确保不小于0
    for code, rem in pairs(remaining) do
        if rem < 0 then remaining[code] = 0 end
    end

    return remaining
end

--- 从玩家1视角计算每种牌已被打出/可见的数量
--- 可见牌 = 全部弃牌 + 全部副露（不含玩家1手牌，因为记牌器记录的是场上打出的牌）
---@param snapshot table GameLogic:GetSnapshot()
---@return table<integer,integer> {tileCode -> playedCount(0~4)}
function M.CalcPlayedTiles(snapshot)
    local played = {}
    local allCodes = M.GetAllTileCodes()
    for _, code in ipairs(allCodes) do
        played[code] = 0
    end

    -- 加上全部4家弃牌
    for i = 1, 4 do
        local p = snapshot.players[i]
        if p then
            for _, code in ipairs(p.discards) do
                played[code] = (played[code] or 0) + 1
            end
        end
    end

    -- 加上全部4家副露中的牌
    -- 注意：碰/明杠/吃时，被碰的那张牌来自弃牌堆（meld.from 有值），
    -- 而弃牌堆中那张牌仍然保留在 discards 里，所以会被重复计算一次。
    -- 因此，对于有 from 字段的副露，只计入不含来源牌的部分。
    for i = 1, 4 do
        local p = snapshot.players[i]
        if p then
            for _, meld in ipairs(p.melds) do
                if meld.from then
                    -- 碰/明杠/吃：其中1张来自弃牌堆（已在 discards 中计过）
                    -- 需要跳过1张，避免重复计数
                    -- 弃牌堆中保留的牌就是 meld.tiles 的第一张（碰/杠同种牌，吃则各种牌）
                    for j, code in ipairs(meld.tiles) do
                        if j > 1 then
                            played[code] = (played[code] or 0) + 1
                        end
                    end
                else
                    -- 暗杠：全部来自手牌，全部计入
                    for _, code in ipairs(meld.tiles) do
                        played[code] = (played[code] or 0) + 1
                    end
                end
            end
        end
    end

    -- 确保不超过4
    for code, cnt in pairs(played) do
        if cnt > 4 then played[code] = 4 end
    end

    return played
end

--- 分析玩家1当前手牌的听牌情况（14张=3n+2时）
--- 遍历每种可打出的牌，计算打出后听什么
---@param snapshot table
---@return table[] results {discard=code, waits=code[], waitCounts={code->remaining}}
---@return boolean isTenpai 是否至少有一种打法能听牌
function M.AnalyzeTenpai(snapshot)
    local p1 = snapshot.players[1]
    if not p1 then return {}, false end

    local hand = p1.hand
    -- 只在 3n+2 张时分析（玩家回合，通常14张）
    if #hand % 3 ~= 2 then return {}, false end

    local remaining = M.CalcRemainingTiles(snapshot)
    local results = {}
    local isTenpai = false
    local seen = {} -- 避免重复分析同种牌

    for i = 1, #hand do
        local discardCode = hand[i]
        if not seen[discardCode] then
            seen[discardCode] = true

            -- 假设打出这张 → 3n+1 张手牌
            local testHand = TileSet.Copy(hand)
            TileSet.RemoveFromHand(testHand, discardCode)
            local waits = HandEval.GetListening(testHand)

            if #waits > 0 then
                isTenpai = true
                local validWaits = {}
                local waitCounts = {}

                for _, w in ipairs(waits) do
                    local rem = remaining[w] or 0
                    -- 如果打出的牌和听的牌相同，剩余要额外减1
                    -- （因为打出后该牌进入弃牌堆，snapshot 还没反映这次出牌）
                    local adjustedRem = rem
                    if w == discardCode then
                        adjustedRem = adjustedRem - 1
                    end
                    if adjustedRem > 0 then
                        validWaits[#validWaits + 1] = w
                        waitCounts[w] = adjustedRem
                    end
                end

                if #validWaits > 0 then
                    -- 计算总听牌张数
                    local totalWaits = 0
                    for _, c in pairs(waitCounts) do
                        totalWaits = totalWaits + c
                    end
                    results[#results + 1] = {
                        discard = discardCode,
                        waits = validWaits,
                        waitCounts = waitCounts,
                        totalWaits = totalWaits,
                    }
                end
            end
        end
    end

    -- 按总听牌张数降序排列（最优先显示听牌最多的）
    table.sort(results, function(a, b)
        return a.totalWaits > b.totalWaits
    end)

    return results, isTenpai
end

return M
