-- ============================================================================
-- AI.lua - AI 玩家策略：出牌、吃碰杠胡决策
-- ============================================================================

local Defs = require("config.MahjongDefs")
local TileSet = require("game.TileSet")
local HandEval = require("game.HandEval")

local AI = {}

-- ============================================================================
-- 出牌策略
-- ============================================================================

--- AI 选择要打出的牌
---@param hand integer[] 手牌
---@param melds table[] 副露
---@return integer tileCode 要打出的牌
function AI.ChooseDiscard(hand, melds)
    if #hand == 0 then return nil end

    local counts = TileSet.CountTiles(hand)
    local scores = {}

    for i, code in ipairs(hand) do
        scores[i] = { code = code, score = AI._EvalTileKeepValue(code, counts, hand, melds) }
    end

    -- 分数最低的牌打出
    table.sort(scores, function(a, b)
        return a.score < b.score
    end)

    return scores[1].code
end

--- 评估一张牌的保留价值（越高越值得保留）
---@param code integer
---@param counts table<integer,integer>
---@param hand integer[]
---@param melds table[]
---@return number
function AI._EvalTileKeepValue(code, counts, hand, melds)
    local suit, value = Defs.Decode(code)
    local cnt = counts[code] or 0
    local score = 0

    -- 对子/刻子价值高
    if cnt >= 3 then
        score = score + 40
    elseif cnt == 2 then
        score = score + 20
    end

    -- 数牌中间值更有用（更容易组顺子）
    if Defs.IsNumberTile(code) then
        -- 边张 1,9 价值低
        if value == 1 or value == 9 then
            score = score + 1
        elseif value == 2 or value == 8 then
            score = score + 3
        else
            score = score + 5
        end

        -- 检查相邻牌（搭子）
        local prev1 = (value > 1) and (counts[Defs.Encode(suit, value - 1)] or 0) or 0
        local prev2 = (value > 2) and (counts[Defs.Encode(suit, value - 2)] or 0) or 0
        local next1 = (value < 9) and (counts[Defs.Encode(suit, value + 1)] or 0) or 0
        local next2 = (value < 8) and (counts[Defs.Encode(suit, value + 2)] or 0) or 0

        -- 连张（如 45）
        if prev1 > 0 then score = score + 8 end
        if next1 > 0 then score = score + 8 end
        -- 间张（如 46）
        if prev2 > 0 and prev1 == 0 then score = score + 4 end
        if next2 > 0 and next1 == 0 then score = score + 4 end
    else
        -- 字牌对子有价值，单张价值低
        if cnt == 1 then
            score = score + 0
        end
    end

    -- 打出后检查听牌数变化
    local testHand = TileSet.Copy(hand)
    TileSet.RemoveFromHand(testHand, code)
    local listening = HandEval.GetListening(testHand)
    if #listening > 0 then
        score = score - 100  -- 打出后能听牌，优先打出（降低保留分）
    end

    return score
end

-- ============================================================================
-- 吃碰杠胡响应策略
-- ============================================================================

--- AI 决定对打出的牌的响应
---@param hand integer[] 手牌
---@param melds table[] 副露
---@param tile integer 被打出的牌
---@param availableActions table[] 可选动作列表
---@return integer action 选择的动作
---@return table|nil extraData 额外数据（如吃的组合）
function AI.DecideClaimAction(hand, melds, tile, availableActions)
    if #availableActions == 0 then
        return Defs.ACTION.PASS, nil
    end

    -- 优先级：胡 > 杠 > 碰 > 吃
    -- 先检查有没有胡
    for _, act in ipairs(availableActions) do
        if act.action == Defs.ACTION.WIN then
            return Defs.ACTION.WIN, nil
        end
    end

    -- 检查杠
    for _, act in ipairs(availableActions) do
        if act.action == Defs.ACTION.KONG then
            return Defs.ACTION.KONG, nil
        end
    end

    -- 检查碰（仅在值得碰的时候碰）
    for _, act in ipairs(availableActions) do
        if act.action == Defs.ACTION.PONG then
            if AI._ShouldPong(hand, melds, tile) then
                return Defs.ACTION.PONG, nil
            end
        end
    end

    -- 检查吃（仅在值得吃的时候吃）
    for _, act in ipairs(availableActions) do
        if act.action == Defs.ACTION.CHI then
            local bestOption = AI._ChooseBestChi(hand, melds, tile, act.options)
            if bestOption then
                return Defs.ACTION.CHI, { tiles = bestOption }
            end
        end
    end

    return Defs.ACTION.PASS, nil
end

--- 判断是否值得碰
function AI._ShouldPong(hand, melds, tile)
    -- 字牌一般值得碰
    if Defs.IsHonorTile(tile) then return true end

    -- 已经有副露了，接近胡牌就碰
    if #melds >= 1 then return true end

    -- 手牌少于10张时倾向碰
    if #hand <= 10 then return true end

    -- 默认一般碰
    return math.random() < 0.7
end

--- 选择最佳吃法
function AI._ChooseBestChi(hand, melds, tile, options)
    if not options or #options == 0 then return nil end

    -- 已经有较多副露，倾向吃
    if #melds >= 2 then
        return options[1]
    end

    -- 手牌较少时倾向吃
    if #hand <= 7 then
        return options[1]
    end

    -- 默认有一定概率吃
    if math.random() < 0.4 then
        return options[1]
    end

    return nil
end

-- ============================================================================
-- 摸牌后的动作决策
-- ============================================================================

--- AI 摸牌后决定是否自摸/暗杠/加杠
---@param hand integer[] 手牌
---@param melds table[] 副露
---@param availableActions table[] 可选动作列表
---@return integer|nil action
---@return table|nil extraData
function AI.DecideDrawAction(hand, melds, availableActions)
    if #availableActions == 0 then return nil, nil end

    -- 先检查自摸
    for _, act in ipairs(availableActions) do
        if act.action == Defs.ACTION.WIN then
            return Defs.ACTION.WIN, nil
        end
    end

    -- 暗杠一般都杠
    for _, act in ipairs(availableActions) do
        if act.action == Defs.ACTION.AN_KONG then
            return Defs.ACTION.AN_KONG, { tile = act.tile }
        end
    end

    -- 加杠看情况
    for _, act in ipairs(availableActions) do
        if act.action == Defs.ACTION.JIA_KONG then
            if math.random() < 0.8 then
                return Defs.ACTION.JIA_KONG, { tile = act.tile }
            end
        end
    end

    return nil, nil
end

return AI
