// ============================================================================
// MahjongConfig.h - XML 配置加载器
// ============================================================================
//
// 本文件定义从外部 XML 配置文件加载游戏参数的系统。
//
// 设计目的:
//   将游戏的可调参数（底分、超时、番型开关等）从代码中分离，
//   通过 XML 配置文件管理，实现不改代码即可调整游戏规则。
//
// 配置文件结构 (mahjong_config.xml):
//   <MahjongConfig>
//     <GameParams>
//       <baseScore>8</baseScore>           <!-- 基础底分 -->
//       <turnTimeoutSec>15</turnTimeoutSec> <!-- 出牌超时 -->
//       ...
//     </GameParams>
//     <FanConfig>
//       <Fan type="0" name="平胡" value="1" enabled="1" />
//       <Fan type="1" name="自摸" value="1" enabled="1" />
//       ...
//     </FanConfig>
//   </MahjongConfig>
//
// 使用方式:
//   ConfigLoader loader;
//   if (loader.LoadFromFile("mahjong_config.xml")) {
//       int base = loader.GetGameParams().baseScore;
//       bool chiAllowed = loader.GetGameParams().allowChi;
//       int fanVal = loader.GetFanValue(FanType::ZI_MO);
//   }
//
// 解析策略:
//   使用简易字符串匹配解析 XML（不依赖 TinyXML 等外部库）。
//   优点: 零外部依赖
//   缺点: 不支持复杂 XML 特性（属性嵌套、CDATA、注释内标签等）
//   生产环境建议替换为 TinyXML2 或 rapidxml。
//
// C++98 严格模式, 允许使用 STL 容器
// ============================================================================

#ifndef MAHJONG_CONFIG_LOADER_H
#define MAHJONG_CONFIG_LOADER_H

#include "MahjongDefs.h"
#include <string>
#include <vector>

// ============================================================================
// FanConfigEntry - 番型配置条目
// ============================================================================
// 对应 XML 中的 <Fan type="0" name="平胡" value="1" enabled="1" />
// 每种番型一个条目，可独立配置番数和开关。
// ============================================================================
struct FanConfigEntry {
    int         fanType;        // 番型枚举值 (FanType::Enum)
    std::string name;           // 番型名称（如 "平胡"、"自摸"）
    int         value;          // 番数（可覆盖 MahjongDefs.h 中的默认值）
    bool        enabled;        // 是否启用该番型

    FanConfigEntry()
        : fanType(0), value(0), enabled(true)
    {}
};

// ============================================================================
// GameParamConfig - 游戏参数配置
// ============================================================================
// 对应 XML 中的 <GameParams> 区段。
// 所有字段都有合理的默认值，XML 中未配置的字段使用默认值。
//
// 参数分类:
//   ┌─────────────────┬────────────────────────────────────┐
//   │ 积分相关         │ baseScore, initialScore            │
//   │ 时间相关         │ turnTimeoutSec, claimTimeoutSec    │
//   │ AI 相关          │ aiThinkMin, aiThinkMax             │
//   │ 规则开关         │ allowChi, allowJiaKong, maxRounds  │
//   └─────────────────┴────────────────────────────────────┘
// ============================================================================
struct GameParamConfig {
    int     baseScore;          // 基础底分（默认 8）
                                // 最终得分 = baseScore × 番数
    int     initialScore;       // 初始积分（默认 500）
                                // 每局开始时的基础分
    int     turnTimeoutSec;     // 出牌超时（默认 15 秒）
                                // 超时则服务器自动代打
    int     claimTimeoutSec;    // 吃碰杠胡响应超时（默认 15 秒）
                                // 超时则自动 PASS
    int     maxRounds;          // 最大局数（默认 0 = 无限）
                                // 达到后房间自动关闭
    float   aiThinkMin;         // AI 最短思考时间（默认 2.0 秒）
                                // 模拟真人思考延迟
    float   aiThinkMax;         // AI 最长思考时间（默认 3.0 秒）
                                // 实际思考时间在 [min, max] 间随机
    bool    allowChi;           // 是否允许吃牌（默认 true）
                                // 部分地方规则禁止吃
    bool    allowJiaKong;       // 是否允许加杠（默认 true）
                                // 部分规则禁止加杠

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
// ConfigLoader - 全局配置管理器
// ============================================================================
//
// 负责从 XML 文件读取配置，并提供查询接口。
//
// 生命周期:
//   1. 构造（使用默认配置）
//   2. LoadFromFile() 加载 XML（覆盖默认值）
//   3. 通过 Get* 方法查询配置
//
// 线程安全:
//   加载阶段非线程安全（通常在服务器启动时单线程执行）。
//   查询阶段只读，线程安全。
// ============================================================================
class ConfigLoader {
public:
    ConfigLoader();
    ~ConfigLoader();

    /// 从 XML 文件加载配置
    /// @param xmlPath XML 文件路径
    /// @return 是否加载成功
    /// @note 文件大小上限 64KB，超出返回 false
    bool LoadFromFile(const char* xmlPath);

    /// 获取游戏参数配置（只读引用）
    const GameParamConfig& GetGameParams() const { return gameParams_; }

    /// 获取所有番型配置条目
    const std::vector<FanConfigEntry>& GetFanEntries() const { return fanEntries_; }

    /// 查询指定番型是否启用
    /// @param fanType FanType::Enum 枚举值
    /// @return 是否启用（未配置的番型默认启用）
    bool IsFanEnabled(int fanType) const;

    /// 获取指定番型的番数
    /// @param fanType FanType::Enum 枚举值
    /// @return 番数值（优先使用 XML 配置，未配置则使用 FAN_TABLE 默认值）
    int GetFanValue(int fanType) const;

private:
    GameParamConfig                 gameParams_;    // 游戏参数
    std::vector<FanConfigEntry>     fanEntries_;    // 番型配置列表

    // --- 解析方法 ---

    /// 解析 <GameParams> 区段
    /// @return 解析是否成功（区段不存在也算成功，使用默认值）
    bool ParseGameParams(const std::string& xmlContent);

    /// 解析 <FanConfig> 区段中的所有 <Fan .../> 条目
    bool ParseFanConfig(const std::string& xmlContent);

    // --- 简易 XML 标签值提取工具 ---
    // 从 XML 字符串中提取 <tag>value</tag> 的 value 部分
    // 不支持属性、嵌套、CDATA 等复杂特性

    /// 提取整数值: <tag>123</tag> → 123
    static bool ExtractTagInt(const std::string& xml, const std::string& tag, int& outVal);

    /// 提取浮点值: <tag>1.5</tag> → 1.5f
    static bool ExtractTagFloat(const std::string& xml, const std::string& tag, float& outVal);

    /// 提取布尔值: <tag>1</tag> → true, <tag>0</tag> → false
    static bool ExtractTagBool(const std::string& xml, const std::string& tag, bool& outVal);

    /// 提取字符串值: <tag>hello</tag> → "hello"
    static bool ExtractTagStr(const std::string& xml, const std::string& tag, std::string& outStr);

    // 禁止拷贝（C++98 惯用法）
    ConfigLoader(const ConfigLoader&);
    ConfigLoader& operator=(const ConfigLoader&);
};

#endif // MAHJONG_CONFIG_LOADER_H
