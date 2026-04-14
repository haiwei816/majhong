-- ============================================================================
-- main.lua - 麻将游戏入口文件
-- ============================================================================

local UI = require("urhox-libs/UI")
local Standalone = require("network.Standalone")

-- ============================================================================
-- 全局变量
-- ============================================================================

---@type table
local controller_ = nil    -- 游戏控制器（Standalone / Client）

-- ============================================================================
-- 生命周期
-- ============================================================================

function Start()
    graphics.windowTitle = "麻将"

    -- 初始化随机种子
    math.randomseed(os.time())

    -- 初始化 UI 系统
    UI.Init({
        fonts = {
            { family = "sans", weights = {
                normal = "Fonts/MiSans-Regular.ttf",
            } }
        },
        scale = UI.Scale.DEFAULT,
    })

    -- 创建控制器（单机模式）
    controller_ = Standalone.New()
    controller_:ShowMenu()

    -- 订阅更新事件
    SubscribeToEvent("Update", "HandleUpdate")
    SubscribeToEvent("KeyDown", "HandleKeyDown")

    print("=== 麻将游戏启动 ===")
end

function Stop()
    UI.Shutdown()
end

-- ============================================================================
-- 事件处理
-- ============================================================================

---@param eventType string
---@param eventData UpdateEventData
function HandleUpdate(eventType, eventData)
    local dt = eventData["TimeStep"]:GetFloat()

    if controller_ then
        controller_:Update(dt)
    end
end

---@param eventType string
---@param eventData KeyDownEventData
function HandleKeyDown(eventType, eventData)
    local key = eventData["Key"]:GetInt()

    if key == KEY_ESCAPE then
        -- ESC 返回菜单
        if controller_ and controller_.state == "playing" then
            controller_:ShowMenu()
        end
    end
end
