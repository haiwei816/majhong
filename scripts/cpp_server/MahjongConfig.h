// ============================================================================
// MahjongConfig.h - XML 配置加载
// ============================================================================
// 加载外部 XML 配置表, 支持番型配置、游戏参数、AI 参数等
// 使用简易 XML 解析 (不依赖外部库)
//
// XML 配置文件示例见 mahjong_config.xml
// C++98 严格模式, 允许使用 STL 容器
// ============================================================================

#ifndef MAHJONG_CONFIG_LOADER_H
#define MAHJONG_CONFIG_LOADER_H

#include "MahjongDefs.h"
#include <string>
#include <vector>

// ============================================================================
// 番型配置条目
// ============================================================================
struct FanConfigEntry {
    int         fanType;        // FanType::Enum
    std::string name;           // 番型名称
    int         value;          // 番数
    bool        enabled;        // 是否启用

    FanConfigEntry()
        : fanType(0), value(0), enabled(true)
    {}
};

// ============================================================================
// 游戏参数配置
// ============================================================================
struct GameParamConfig {
    int     baseScore;          // 基础底分
    int     initialScore;       // 初始积分
    int     turnTimeoutSec;     // 出牌超时(秒)
    int     claimTimeoutSec;    // 响应超时(秒)
    int     maxRounds;          // 最大局数 (0=无限)
    float   aiThinkMin;         // AI 最短思考时间
    float   aiThinkMax;         // AI 最长思考时间
    bool    allowChi;           // 是否允许吃
    bool    allowJiaKong;       // 是否允许加杠

    GameParamConfig()
        : baseScore(8)
        , initialScore(500)
        , turnTimeoutSec(15)
        , claimTimeoutSec(15)
        , maxRounds(0)
        , aiThinkMin(2.0f)
        , aiThinkMax(3.0f)
        , allowChi(true)
        , allowJiaKong(true)
    {}
};

// ============================================================================
// 全局配置管理器
// ============================================================================
class ConfigLoader {
public:
    ConfigLoader();
    ~ConfigLoader();

    // 从 XML 文件加载配置
    // 返回: 是否加载成功
    bool LoadFromFile(const char* xmlPath);

    // 获取游戏参数
    const GameParamConfig& GetGameParams() const { return gameParams_; }

    // 获取番型配置
    const std::vector<FanConfigEntry>& GetFanEntries() const { return fanEntries_; }

    // 查询指定番型是否启用
    bool IsFanEnabled(int fanType) const;

    // 获取指定番型的番数 (可被配置覆盖)
    int GetFanValue(int fanType) const;

private:
    GameParamConfig                 gameParams_;
    std::vector<FanConfigEntry>     fanEntries_;

    // 解析辅助
    bool ParseGameParams(const std::string& xmlContent);
    bool ParseFanConfig(const std::string& xmlContent);

    // 简易 XML 值提取 (不依赖外部库)
    static bool ExtractTagInt(const std::string& xml, const std::string& tag, int& outVal);
    static bool ExtractTagFloat(const std::string& xml, const std::string& tag, float& outVal);
    static bool ExtractTagBool(const std::string& xml, const std::string& tag, bool& outVal);
    static bool ExtractTagStr(const std::string& xml, const std::string& tag, std::string& outStr);

    // 禁止拷贝
    ConfigLoader(const ConfigLoader&);
    ConfigLoader& operator=(const ConfigLoader&);
};

#endif // MAHJONG_CONFIG_LOADER_H
