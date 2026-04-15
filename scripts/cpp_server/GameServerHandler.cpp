// ============================================================================
// GameServerHandler.cpp - GameServer 端客户端请求处理实现
// ============================================================================
//
// 本文件实现 GameServerHandler 的所有方法。
//
// 核心职责:
//   将客户端 Lua 发来的请求（已解析为 ClientRequest）路由到
//   MahjongRoom 的对应方法，并将 SessionServer 的创建房间消息
//   转化为实际的房间初始化流程。
//
// 请求处理流程:
//   客户端 LuaTable → ClientRequest → OnClientRequest()
//     → FindPlayerIdx(userId)  -- 将 userId 映射为座位号
//     → switch(req.type)       -- 按类型路由
//       ├── DISCARD         → room_->OnDiscard(playerIdx, tile)
//       ├── DECLARE_ACTION  → room_->OnDeclareAction(playerIdx, action, chi)
//       ├── ZI_MO           → room_->OnZiMo(playerIdx)
//       ├── AN_KONG         → room_->OnAnKong(playerIdx, tile)
//       ├── JIA_KONG        → room_->OnJiaKong(playerIdx, tile)
//       ├── READY           → (由 SessionServer 处理，此处仅标记)
//       ├── CHAT            → (由独立系统处理，此处忽略)
//       └── default         → false
//
// C++98 严格模式, 允许使用 STL 容器
// ============================================================================

#include "IMatchManager.h"
#include "MahjongRoom.h"

// ============================================================================
// 构造/析构
// ============================================================================

GameServerHandler::GameServerHandler()
    : room_(NULL)       // 初始未绑定房间
{
}

GameServerHandler::~GameServerHandler()
{
    // room_ 由外部管理（通常是 RoomManager 或对象池），不在此处 delete
    // 仅清除引用，防止悬挂指针
}

/// 绑定房间实例
/// 一个 Handler 同一时刻只服务一个房间
void GameServerHandler::BindRoom(MahjongRoom* room)
{
    room_ = room;
}

// ============================================================================
// 通过 userId 查找 playerIdx（座位号映射）
// ============================================================================
//
// 遍历房间中所有玩家，找到 userId 对应的座位号。
// 时间复杂度 O(PLAYER_COUNT)，固定 4 次比较，无需优化。
//
// @param userId 玩家唯一ID
// @return 座位号 0-3，未找到返回 -1
// ============================================================================

int GameServerHandler::FindPlayerIdx(int userId) const
{
    if (!room_) return -1;

    for (int i = 0; i < MahjongConfig::PLAYER_COUNT; ++i)
    {
        if (room_->GetPlayer(i).userId == userId)
        {
            return i;
        }
    }
    return -1;  // 玩家不在此房间
}

// ============================================================================
// 核心入口: OnClientRequest
// ============================================================================
//
// 所有客户端游戏请求的统一入口。
//
// 安全检查:
//   1. room_ 非空（已绑定房间）
//   2. userId 能找到对应的 playerIdx（玩家在房间内）
//
// 路由规则:
//   每种请求类型对应 MahjongRoom 的一个公开方法。
//   READY 和 CHAT 不由游戏逻辑处理，分别属于 SessionServer 和聊天系统。
// ============================================================================

bool GameServerHandler::OnClientRequest(const ClientProtocol::ClientRequest& req)
{
    if (!room_) return false;

    // 将 userId 映射为座位号
    int playerIdx = FindPlayerIdx(req.userId);
    if (playerIdx < 0) return false;    // 玩家不在此房间

    // 按请求类型路由到 MahjongRoom 的对应方法
    switch (req.type)
    {
    case ClientProtocol::RequestType::DISCARD:
        // 出牌: 玩家在自己的回合选择打出一张牌
        return room_->OnDiscard(playerIdx, req.tile);

    case ClientProtocol::RequestType::DECLARE_ACTION:
        // 声明动作: 吃/碰/杠/胡/过（响应他人出牌）
        return room_->OnDeclareAction(playerIdx,
                                       static_cast<Action::Enum>(req.action),
                                       req.chiChoice);

    case ClientProtocol::RequestType::ZI_MO:
        // 自摸: 摸到牌后声明自摸胡牌
        return room_->OnZiMo(playerIdx);

    case ClientProtocol::RequestType::AN_KONG:
        // 暗杠: 摸到牌后，手中有 4 张同种牌，声明暗杠
        return room_->OnAnKong(playerIdx, req.tile);

    case ClientProtocol::RequestType::JIA_KONG:
        // 加杠: 摸到牌后，已碰过的牌凑齐第 4 张，声明加杠
        return room_->OnJiaKong(playerIdx, req.tile);

    case ClientProtocol::RequestType::READY:
        // 准备状态由 SessionServer 管理
        // GameServer 仅做标记，不影响游戏逻辑
        return true;

    case ClientProtocol::RequestType::CHAT:
        // 聊天消息由独立的聊天系统处理
        // GameServer 不负责聊天转发
        return true;

    default:
        // 未知请求类型，返回失败
        return false;
    }
}

// ============================================================================
// 处理 SessionServer 创建房间请求
// ============================================================================
//
// 当 SessionServer 匹配成功后，发送 SS2GS_CreateRoom 消息。
// 本方法将消息转化为实际的房间初始化流程。
//
// 处理步骤:
//   1. 初始化房间（设定玩家数量）
//   2. 设置每个玩家的信息（座位号、用户ID）
//   3. 自动开始第一局（StartRound）
//
// @note 所有玩家默认视为真人，AI 由 SessionServer 在匹配阶段标记
// ============================================================================

bool GameServerHandler::OnCreateRoom(const SS2GS_CreateRoom& msg)
{
    if (!room_) return false;

    // 步骤1: 初始化房间
    // 参数: 玩家数量, 事件监听器(NULL = 无外部监听)
    room_->Init(msg.playerCount, NULL);

    // 步骤2: 设置每个玩家的信息
    for (int i = 0; i < msg.playerCount; ++i)
    {
        room_->SetPlayerInfo(
            msg.players[i].seatIdx,     // 座位号 (0-3)
            msg.players[i].userId,      // 用户ID
            true                        // isHuman: 全部视为真人
            // 注: AI 玩家由 SessionServer 在匹配阶段标记,
            //     GameServer 侧通过 MahjongPlayer.isAI 字段区分
        );
    }

    // 步骤3: 开始第一局
    room_->StartRound();
    return true;
}

// ============================================================================
// LuaTable 适配层示例 (伪代码, 实际由引擎提供 LuaTable 定义)
// ============================================================================
//
// 以下展示如何将客户端 Lua 发送的 LuaTable 转换为 ClientRequest:
//
// bool OnClientRequest(const LuaTable& luaTable)
// {
//     ClientProtocol::ClientRequest req;
//     req.type = (ClientProtocol::RequestType::Enum)luaTable.GetInt("type");
//     req.userId = luaTable.GetInt("userId");
//     req.tile = luaTable.GetInt("tile");
//     req.action = luaTable.GetInt("action");
//
//     if (luaTable.HasKey("chiTiles"))
//     {
//         LuaTable chiTable = luaTable.GetTable("chiTiles");
//         req.chiChoice = ChiOption(
//             chiTable.GetInt(1),     // 吃牌组合的第一张
//             chiTable.GetInt(2),     // 吃牌组合的第二张
//             chiTable.GetInt(3)      // 吃牌组合的第三张（被吃的牌）
//         );
//     }
//
//     return OnClientRequest(req);
// }
