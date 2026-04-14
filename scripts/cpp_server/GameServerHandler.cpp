// ============================================================================
// GameServerHandler.cpp - GameServer 端客户端请求处理实现
// ============================================================================
// C++98 严格模式, 允许使用 STL 容器
// ============================================================================

#include "IMatchManager.h"
#include "MahjongRoom.h"

// ============================================================================
// 构造/析构
// ============================================================================

GameServerHandler::GameServerHandler()
    : room_(NULL)
{
}

GameServerHandler::~GameServerHandler()
{
    // room_ 由外部管理, 不 delete
}

void GameServerHandler::BindRoom(MahjongRoom* room)
{
    room_ = room;
}

// ============================================================================
// 通过 userId 查找 playerIdx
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
    return -1;
}

// ============================================================================
// 核心入口: OnClientRequest
// ============================================================================

bool GameServerHandler::OnClientRequest(const ClientProtocol::ClientRequest& req)
{
    if (!room_) return false;

    int playerIdx = FindPlayerIdx(req.userId);
    if (playerIdx < 0) return false;

    switch (req.type)
    {
    case ClientProtocol::RequestType::DISCARD:
        return room_->OnDiscard(playerIdx, req.tile);

    case ClientProtocol::RequestType::DECLARE_ACTION:
        return room_->OnDeclareAction(playerIdx,
                                       static_cast<Action::Enum>(req.action),
                                       req.chiChoice);

    case ClientProtocol::RequestType::ZI_MO:
        return room_->OnZiMo(playerIdx);

    case ClientProtocol::RequestType::AN_KONG:
        return room_->OnAnKong(playerIdx, req.tile);

    case ClientProtocol::RequestType::JIA_KONG:
        return room_->OnJiaKong(playerIdx, req.tile);

    case ClientProtocol::RequestType::READY:
        // 准备状态由 SessionServer 管理, 此处仅标记
        return true;

    case ClientProtocol::RequestType::CHAT:
        // 聊天由独立系统处理, 此处忽略
        return true;

    default:
        return false;
    }
}

// ============================================================================
// 处理 SessionServer 创建房间请求
// ============================================================================

bool GameServerHandler::OnCreateRoom(const SS2GS_CreateRoom& msg)
{
    if (!room_) return false;

    room_->Init(msg.playerCount, NULL);

    for (int i = 0; i < msg.playerCount; ++i)
    {
        room_->SetPlayerInfo(
            msg.players[i].seatIdx,
            msg.players[i].userId,
            true  // 全部视为真人, AI 由 SessionServer 标记
        );
    }

    room_->StartRound();
    return true;
}

// ============================================================================
// LuaTable 适配层示例 (伪代码, 实际由引擎提供 LuaTable 定义)
// ============================================================================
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
//             chiTable.GetInt(1),
//             chiTable.GetInt(2),
//             chiTable.GetInt(3)
//         );
//     }
//
//     return OnClientRequest(req);
// }
