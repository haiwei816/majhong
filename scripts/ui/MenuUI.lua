-- ============================================================================
-- MenuUI.lua - 菜单界面 & 结算界面（美化版）
-- ============================================================================

local UI = require("urhox-libs/UI")
local Defs = require("config.MahjongDefs")

local MenuUI = {}

-- 风位名称
local WIND_NAMES = { "东", "南", "西", "北" }
-- 风位颜色
local WIND_COLORS = {
    { 255, 220, 100, 255 },  -- 东 金色
    { 100, 200, 255, 255 },  -- 南 蓝色
    { 150, 255, 150, 255 },  -- 西 绿色
    { 255, 160, 160, 255 },  -- 北 红色
}

-- ============================================================================
-- 主菜单
-- ============================================================================

--- 创建主菜单
---@param callbacks table { onStartAI, onStartOnline }
---@return table root
function MenuUI.CreateMainMenu(callbacks)
    callbacks = callbacks or {}

    return UI.Panel {
        id = "mainMenu",
        width = "100%",
        height = "100%",
        backgroundGradient = {
            type = "radial",
            from = { 30, 90, 60, 255 },
            to   = { 8, 35, 20, 255 },
        },
        justifyContent = "center",
        alignItems = "center",
        children = {
            -- 标题卡片
            UI.Panel {
                width = "90%",
                maxWidth = 400,
                padding = 36,
                gap = 18,
                backgroundGradient = {
                    type = "linear",
                    direction = "to bottom",
                    from = { 30, 75, 50, 245 },
                    to   = { 18, 50, 35, 250 },
                },
                borderRadius = 24,
                borderWidth = 1,
                borderColor = { 80, 180, 120, 120 },
                boxShadow = {
                    { x = 0, y = 4, blur = 20, color = { 0, 0, 0, 100 } },
                    { x = 0, y = 0, blur = 40, color = { 40, 160, 90, 40 } },
                },
                alignItems = "center",
                children = {
                    -- 标题
                    UI.Label {
                        text = "麻 将",
                        fontSize = 40,
                        fontColor = { 255, 225, 100, 255 },
                    },
                    UI.Label {
                        text = "四人国标麻将",
                        fontSize = 13,
                        fontColor = { 160, 200, 175, 180 },
                        marginBottom = 12,
                    },
                    -- 装饰牌面
                    UI.Panel {
                        flexDirection = "row",
                        justifyContent = "center",
                        gap = 8,
                        marginBottom = 16,
                        children = {
                            MenuUI._DecoTile("中", { 210, 35, 35, 255 }),
                            MenuUI._DecoTile("发", { 25, 150, 55, 255 }),
                            MenuUI._DecoTile("白", { 90, 90, 170, 255 }),
                        },
                    },
                    -- 分隔线
                    UI.Panel {
                        width = "80%",
                        height = 1,
                        backgroundGradient = {
                            type = "linear",
                            direction = "to right",
                            from = { 80, 160, 110, 0 },
                            to   = { 80, 160, 110, 120 },
                        },
                        marginBottom = 4,
                    },
                    -- 人机对战按钮
                    UI.Button {
                        text = "人机对战",
                        width = 240,
                        height = 50,
                        fontSize = 18,
                        variant = "primary",
                        borderRadius = 12,
                        boxShadow = {
                            { x = 0, y = 3, blur = 10, color = { 0, 0, 0, 60 } },
                        },
                        transition = "backgroundColor 0.2s ease",
                        onClick = function(self)
                            if callbacks.onStartAI then
                                callbacks.onStartAI()
                            end
                        end,
                    },
                    -- 匹配对战按钮
                    UI.Button {
                        text = "匹配对战",
                        width = 240,
                        height = 50,
                        fontSize = 18,
                        borderRadius = 12,
                        backgroundColor = { 50, 120, 180, 240 },
                        boxShadow = {
                            { x = 0, y = 3, blur = 10, color = { 0, 0, 0, 60 } },
                        },
                        transition = "backgroundColor 0.2s ease",
                        onClick = function(self)
                            if callbacks.onStartOnline then
                                callbacks.onStartOnline()
                            end
                        end,
                    },
                    -- 版本号
                    UI.Label {
                        text = "v1.0",
                        fontSize = 10,
                        fontColor = { 100, 130, 115, 120 },
                        marginTop = 6,
                    },
                },
            },
        },
    }
end

--- 装饰用牌面（带阴影和渐变）
function MenuUI._DecoTile(text, color)
    return UI.Panel {
        width = 44,
        height = 58,
        backgroundGradient = {
            type = "linear",
            direction = "to bottom",
            from = { 255, 254, 245, 255 },
            to   = { 235, 228, 210, 255 },
        },
        borderRadius = 5,
        borderWidth = 1,
        borderColor = { 180, 170, 150, 200 },
        boxShadow = {
            { x = 1, y = 2, blur = 6, color = { 0, 0, 0, 50 } },
        },
        justifyContent = "center",
        alignItems = "center",
        children = {
            UI.Label {
                text = text,
                fontSize = 24,
                fontColor = color,
            },
        },
    }
end

-- ============================================================================
-- 结算界面
-- ============================================================================

--- 创建结算界面
---@param data table { winnerIdx, isZiMo, tile, fans, score, isDraw, deltas, scores }
---@param callbacks table { onContinue, onBackToMenu }
---@return table root
function MenuUI.CreateSettlement(data, callbacks)
    callbacks = callbacks or {}
    data = data or {}

    local title = "流局"
    local titleColor = { 200, 200, 200, 255 }
    local detailChildren = {}

    if data.isDraw then
        title = "流 局"
        titleColor = { 180, 200, 210, 255 }
        detailChildren[#detailChildren + 1] = UI.Label {
            text = "牌墙摸完，无人胡牌",
            fontSize = 14,
            fontColor = { 160, 170, 175, 200 },
        }
    else
        local winnerName = (data.winnerIdx == 1) and "你" or ("玩家" .. data.winnerIdx)
        if data.winnerIdx == 1 then
            title = "你 赢 了！"
            titleColor = { 255, 220, 100, 255 }
        else
            title = winnerName .. " 胡了"
            titleColor = { 220, 110, 110, 255 }
        end

        -- 胡牌方式
        local method = data.isZiMo and "自摸" or "点炮"
        detailChildren[#detailChildren + 1] = UI.Panel {
            flexDirection = "row",
            justifyContent = "center",
            alignItems = "center",
            gap = 8,
            children = {
                UI.Label {
                    text = method,
                    fontSize = 16,
                    fontColor = { 255, 255, 255, 220 },
                },
                UI.Label {
                    text = "·",
                    fontSize = 16,
                    fontColor = { 255, 255, 255, 100 },
                },
                UI.Label {
                    text = (data.score or 0) .. "分",
                    fontSize = 16,
                    fontColor = { 255, 220, 100, 255 },
                },
            },
        }

        -- 番型列表
        if data.fans then
            for _, fan in ipairs(data.fans) do
                detailChildren[#detailChildren + 1] = UI.Panel {
                    flexDirection = "row",
                    justifyContent = "space-between",
                    width = "100%",
                    paddingHorizontal = 8,
                    children = {
                        UI.Label {
                            text = fan.name,
                            fontSize = 13,
                            fontColor = { 210, 215, 220, 255 },
                        },
                        UI.Label {
                            text = fan.value .. "番",
                            fontSize = 13,
                            fontColor = { 255, 200, 80, 255 },
                        },
                    },
                }
            end
        end
    end

    -- 构建积分排名表格
    local scoreTableChildren = {}
    if data.scores and data.deltas then
        -- 排名排序（按累计积分降序）
        local ranking = { 1, 2, 3, 4 }
        table.sort(ranking, function(a, b)
            return (data.scores[a] or 0) > (data.scores[b] or 0)
        end)

        -- 表头
        scoreTableChildren[#scoreTableChildren + 1] = UI.Panel {
            flexDirection = "row",
            width = "100%",
            paddingHorizontal = 6,
            paddingVertical = 4,
            children = {
                UI.Label { text = "#",    fontSize = 11, fontColor = { 150, 170, 160, 180 }, width = 22 },
                UI.Label { text = "风位", fontSize = 11, fontColor = { 150, 170, 160, 180 }, width = 40 },
                UI.Label { text = "玩家", fontSize = 11, fontColor = { 150, 170, 160, 180 }, flexGrow = 1 },
                UI.Label { text = "本局",  fontSize = 11, fontColor = { 150, 170, 160, 180 }, width = 55, textAlign = "right" },
                UI.Label { text = "总分",  fontSize = 11, fontColor = { 150, 170, 160, 180 }, width = 55, textAlign = "right" },
            },
        }
        -- 表头分隔线
        scoreTableChildren[#scoreTableChildren + 1] = UI.Panel {
            width = "100%",
            height = 1,
            backgroundColor = { 255, 255, 255, 40 },
        }

        -- 每个玩家的行
        for rank, pIdx in ipairs(ranking) do
            local delta = data.deltas[pIdx] or 0
            local total = data.scores[pIdx] or 0
            local isMe = (pIdx == 1)
            local windColor = WIND_COLORS[pIdx] or { 200, 200, 200, 255 }

            -- delta 文本和颜色
            local deltaText, deltaColor
            if delta > 0 then
                deltaText = "+" .. delta
                deltaColor = { 100, 230, 120, 255 }
            elseif delta < 0 then
                deltaText = tostring(delta)
                deltaColor = { 240, 100, 100, 255 }
            else
                deltaText = "0"
                deltaColor = { 180, 180, 180, 200 }
            end

            -- 玩家名
            local playerName = isMe and "我" or ("玩家" .. pIdx)

            -- 行背景色：自己高亮
            local rowBg = { 0, 0, 0, 0 }
            if isMe then
                rowBg = { 255, 220, 100, 20 }
            end

            -- 排名标记
            local rankText = tostring(rank)
            local rankColor = { 180, 180, 180, 200 }
            if rank == 1 then
                rankColor = { 255, 215, 0, 255 }
            elseif rank == 2 then
                rankColor = { 200, 200, 210, 255 }
            elseif rank == 3 then
                rankColor = { 200, 160, 100, 255 }
            end

            scoreTableChildren[#scoreTableChildren + 1] = UI.Panel {
                flexDirection = "row",
                width = "100%",
                paddingHorizontal = 6,
                paddingVertical = 6,
                backgroundColor = rowBg,
                borderRadius = 4,
                alignItems = "center",
                children = {
                    -- 排名
                    UI.Label {
                        text = rankText,
                        fontSize = 13,
                        fontColor = rankColor,
                        width = 22,
                    },
                    -- 风位
                    UI.Label {
                        text = WIND_NAMES[pIdx] or "?",
                        fontSize = 13,
                        fontColor = windColor,
                        width = 40,
                    },
                    -- 玩家名
                    UI.Label {
                        text = playerName,
                        fontSize = 13,
                        fontColor = isMe and { 255, 235, 180, 255 } or { 210, 215, 220, 255 },
                        flexGrow = 1,
                    },
                    -- 本局得失
                    UI.Label {
                        text = deltaText,
                        fontSize = 14,
                        fontColor = deltaColor,
                        width = 55,
                        textAlign = "right",
                    },
                    -- 总分
                    UI.Label {
                        text = tostring(total),
                        fontSize = 14,
                        fontColor = { 255, 255, 255, 240 },
                        width = 55,
                        textAlign = "right",
                    },
                },
            }
        end
    end

    -- 组合完整结算面板
    local cardChildren = {}

    -- 标题
    cardChildren[#cardChildren + 1] = UI.Label {
        text = title,
        fontSize = 28,
        fontColor = titleColor,
    }

    -- 番型详情区域（仅胡牌时显示）
    if #detailChildren > 0 then
        cardChildren[#cardChildren + 1] = UI.Panel {
            width = "100%",
            gap = 4,
            alignItems = "center",
            children = detailChildren,
        }
    end

    -- 分隔线
    cardChildren[#cardChildren + 1] = UI.Panel {
        width = "90%",
        height = 1,
        backgroundGradient = {
            type = "linear",
            direction = "to right",
            from = { 255, 255, 255, 0 },
            to   = { 255, 255, 255, 50 },
        },
        marginVertical = 6,
    }

    -- 积分排名标题
    cardChildren[#cardChildren + 1] = UI.Label {
        text = "积分排名",
        fontSize = 14,
        fontColor = { 180, 200, 190, 200 },
        marginBottom = 2,
    }

    -- 积分表格
    if #scoreTableChildren > 0 then
        cardChildren[#cardChildren + 1] = UI.Panel {
            width = "100%",
            gap = 2,
            backgroundColor = { 0, 0, 0, 40 },
            borderRadius = 8,
            padding = 6,
            children = scoreTableChildren,
        }
    end

    -- 按钮区
    cardChildren[#cardChildren + 1] = UI.Panel {
        flexDirection = "row",
        gap = 14,
        marginTop = 14,
        children = {
            UI.Button {
                text = "再来一局",
                width = 128,
                height = 44,
                fontSize = 16,
                variant = "primary",
                borderRadius = 10,
                boxShadow = {
                    { x = 0, y = 2, blur = 8, color = { 0, 0, 0, 50 } },
                },
                transition = "backgroundColor 0.2s ease",
                onClick = function(self)
                    if callbacks.onContinue then
                        callbacks.onContinue()
                    end
                end,
            },
            UI.Button {
                text = "返回菜单",
                width = 128,
                height = 44,
                fontSize = 16,
                borderRadius = 10,
                backgroundColor = { 70, 75, 80, 220 },
                boxShadow = {
                    { x = 0, y = 2, blur = 8, color = { 0, 0, 0, 50 } },
                },
                transition = "backgroundColor 0.2s ease",
                onClick = function(self)
                    if callbacks.onBackToMenu then
                        callbacks.onBackToMenu()
                    end
                end,
            },
        },
    }

    return UI.Panel {
        id = "settlement",
        position = "absolute",
        left = 0,
        top = 0,
        width = "100%",
        height = "100%",
        backgroundColor = { 0, 0, 0, 180 },
        justifyContent = "center",
        alignItems = "center",
        pointerEvents = "auto",
        children = {
            UI.Panel {
                width = "90%",
                maxWidth = 380,
                padding = 24,
                gap = 8,
                backgroundGradient = {
                    type = "linear",
                    direction = "to bottom",
                    from = { 35, 60, 48, 248 },
                    to   = { 20, 42, 32, 252 },
                },
                borderRadius = 20,
                borderWidth = 1,
                borderColor = { 80, 160, 110, 140 },
                boxShadow = {
                    { x = 0, y = 6, blur = 30, color = { 0, 0, 0, 120 } },
                    { x = 0, y = 0, blur = 50, color = { 40, 140, 80, 30 } },
                },
                alignItems = "center",
                children = cardChildren,
            },
        },
    }
end

return MenuUI
