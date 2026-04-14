// ============================================================================
// MahjongConfig.h - XML 配置加载
// ============================================================================
// 加载外部 XML 配置表, 支持番型配置、游戏参数、AI 参数等
// 使用 TinyXML 风格 API (C++98 兼容)
//
// XML 配置文件示例见 mahjong_config.xml
// C++98 严格模式
// ============================================================================

#ifndef MAHJONG_CONFIG_LOADER_H
#define MAHJONG_CONFIG_LOADER_H

#include "MahjongDefs.h"

// ============================================================================
// 番型配置条目
// ============================================================================
struct FanConfigEntry {
    int         fanType;        // FanType::Enum
    char        name[32];       // 番型名称
    int         value;          // 番数
    bool        enabled;        // 是否启用

    FanConfigEntry()
        : fanType(0), value(0), enabled(true)
    {
        memset(name, 0, sizeof(name));
    }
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
    static const int MAX_FAN_ENTRIES = 16;

    ConfigLoader();
    ~ConfigLoader();

    // 从 XML 文件加载配置
    // 返回: 是否加载成功
    bool LoadFromFile(const char* xmlPath);

    // 获取游戏参数
    const GameParamConfig& GetGameParams() const { return gameParams_; }

    // 获取番型配置
    const FanConfigEntry* GetFanEntries() const { return fanEntries_; }
    int GetFanEntryCount() const { return fanEntryCount_; }

    // 查询指定番型是否启用
    bool IsFanEnabled(int fanType) const;

    // 获取指定番型的番数 (可被配置覆盖)
    int GetFanValue(int fanType) const;

private:
    GameParamConfig gameParams_;
    FanConfigEntry  fanEntries_[MAX_FAN_ENTRIES];
    int             fanEntryCount_;

    // 解析辅助
    bool ParseGameParams(const char* xmlContent);
    bool ParseFanConfig(const char* xmlContent);

    // 简易 XML 值提取 (不依赖外部库)
    static bool ExtractTagInt(const char* xml, const char* tag, int& outVal);
    static bool ExtractTagFloat(const char* xml, const char* tag, float& outVal);
    static bool ExtractTagBool(const char* xml, const char* tag, bool& outVal);
    static bool ExtractTagStr(const char* xml, const char* tag, char* outStr, int maxLen);

    // 禁止拷贝
    ConfigLoader(const ConfigLoader&);
    ConfigLoader& operator=(const ConfigLoader&);
};

#endif // MAHJONG_CONFIG_LOADER_H
