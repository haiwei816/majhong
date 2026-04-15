// ============================================================================
// MahjongConfig.cpp - XML 配置加载实现
// ============================================================================
//
// 本文件实现 ConfigLoader 的所有方法。
//
// 实现分为三个部分:
//   1. 简易 XML 标签值提取（ExtractTag* 系列静态方法）
//   2. 文件加载与区段解析（LoadFromFile, ParseGameParams, ParseFanConfig）
//   3. 配置查询接口（IsFanEnabled, GetFanValue）
//
// XML 解析策略:
//   不使用外部 XML 库（如 TinyXML），而是通过字符串查找实现简易解析。
//   这种方式足以处理结构简单的配置文件，避免引入额外依赖。
//
//   解析 <GameParams> 区段:
//     使用 <tag>value</tag> 模式提取，支持 int/float/bool/string
//
//   解析 <FanConfig> 区段:
//     使用 <Fan type="0" name="平胡" value="1" enabled="1" /> 属性模式提取
//     支持自闭合标签 (/>) 和闭合标签 (</Fan>)
//
// C++98 严格模式, 允许使用 STL 容器
// ============================================================================

#include "MahjongConfig.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

// ============================================================================
// 构造/析构
// ============================================================================

ConfigLoader::ConfigLoader()
{
    // gameParams_ 使用默认构造函数的默认值
    // fanEntries_ 为空，LoadFromFile 后填充
}

ConfigLoader::~ConfigLoader()
{
}

// ############################################################################
//
//  第一部分: 简易 XML 标签值提取
//
//  从 XML 字符串中提取 <tag>value</tag> 格式的值。
//
//  工作原理:
//    1. 构造开始标签 "<tag>" 和结束标签 "</tag>"
//    2. 在 XML 字符串中查找开始标签的位置
//    3. 从开始标签结束位置到结束标签开始位置之间提取值
//    4. 将字符串值转换为目标类型（atoi/atof 等）
//
//  局限性:
//    - 不处理 XML 注释中的标签（可能误匹配）
//    - 不处理 CDATA 区段
//    - 不处理命名空间
//    - 同名标签只匹配第一个
//
// ############################################################################

/// 提取整数值
/// 示例: "<baseScore>8</baseScore>" → outVal = 8
bool ConfigLoader::ExtractTagInt(const std::string& xml, const std::string& tag, int& outVal)
{
    std::string openTag = "<" + tag + ">";
    std::string closeTag = "</" + tag + ">";

    // 查找开始标签
    std::string::size_type start = xml.find(openTag);
    if (start == std::string::npos) return false;
    start += openTag.size();    // 跳过标签本身

    // 查找结束标签
    std::string::size_type end = xml.find(closeTag, start);
    if (end == std::string::npos) return false;

    // 提取值并转换
    std::string val = xml.substr(start, end - start);
    outVal = atoi(val.c_str());
    return true;
}

/// 提取浮点值
/// 示例: "<aiThinkMin>2.0</aiThinkMin>" → outVal = 2.0f
bool ConfigLoader::ExtractTagFloat(const std::string& xml, const std::string& tag, float& outVal)
{
    std::string openTag = "<" + tag + ">";
    std::string closeTag = "</" + tag + ">";

    std::string::size_type start = xml.find(openTag);
    if (start == std::string::npos) return false;
    start += openTag.size();

    std::string::size_type end = xml.find(closeTag, start);
    if (end == std::string::npos) return false;

    std::string val = xml.substr(start, end - start);
    outVal = (float)atof(val.c_str());
    return true;
}

/// 提取布尔值
/// 将整数值解释为布尔: 0 = false, 非0 = true
/// 示例: "<allowChi>1</allowChi>" → outVal = true
bool ConfigLoader::ExtractTagBool(const std::string& xml, const std::string& tag, bool& outVal)
{
    int val = 0;
    if (!ExtractTagInt(xml, tag, val)) return false;
    outVal = (val != 0);
    return true;
}

/// 提取字符串值
/// 示例: "<name>平胡</name>" → outStr = "平胡"
bool ConfigLoader::ExtractTagStr(const std::string& xml, const std::string& tag, std::string& outStr)
{
    std::string openTag = "<" + tag + ">";
    std::string closeTag = "</" + tag + ">";

    std::string::size_type start = xml.find(openTag);
    if (start == std::string::npos) return false;
    start += openTag.size();

    std::string::size_type end = xml.find(closeTag, start);
    if (end == std::string::npos) return false;

    outStr = xml.substr(start, end - start);
    return true;
}

// ############################################################################
//
//  第二部分: 文件加载与区段解析
//
// ############################################################################

// ============================================================================
// LoadFromFile - 加载 XML 配置文件
// ============================================================================
//
// 步骤:
//   1. 以二进制模式打开文件（避免文本模式的换行转换问题）
//   2. 获取文件大小，检查上限（64KB 防护，配置文件不应超过此大小）
//   3. 一次性读入内存
//   4. 分别解析 GameParams 和 FanConfig 区段
//
// @param xmlPath XML 文件路径
// @return 两个区段都解析成功返回 true
// ============================================================================

bool ConfigLoader::LoadFromFile(const char* xmlPath)
{
    // 以二进制模式打开，避免跨平台换行符问题
    FILE* fp = fopen(xmlPath, "rb");
    if (!fp) return false;

    // 获取文件大小
    fseek(fp, 0, SEEK_END);
    long fileSize = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    // 安全检查: 文件不能为空，不能超过 64KB
    if (fileSize <= 0 || fileSize > 64 * 1024)
    {
        fclose(fp);
        return false;
    }

    // 一次性读入 std::string
    std::string buffer;
    buffer.resize(fileSize);
    size_t readSize = fread(&buffer[0], 1, fileSize, fp);
    fclose(fp);
    buffer.resize(readSize);    // 按实际读取大小截断

    // 解析两个区段（都成功才返回 true）
    bool ok = ParseGameParams(buffer) && ParseFanConfig(buffer);
    return ok;
}

// ============================================================================
// ParseGameParams - 解析游戏参数区段
// ============================================================================
//
// 解析 <GameParams> ... </GameParams> 中的各个参数。
// 每个参数独立提取，未找到的参数保持默认值（构造函数中设定）。
//
// 注意: <GameParams> 是可选区段。如果 XML 中不存在，
//       返回 true 并使用所有默认值（不算解析失败）。
// ============================================================================

bool ConfigLoader::ParseGameParams(const std::string& xmlContent)
{
    // 检查区段是否存在（可选区段）
    if (xmlContent.find("<GameParams>") == std::string::npos)
    {
        return true;  // 可选区段, 不存在不算错，使用默认值
    }

    // 逐个提取参数，未找到的保持默认值
    ExtractTagInt(xmlContent, "baseScore", gameParams_.baseScore);
    ExtractTagInt(xmlContent, "initialScore", gameParams_.initialScore);
    ExtractTagInt(xmlContent, "turnTimeoutSec", gameParams_.turnTimeoutSec);
    ExtractTagInt(xmlContent, "claimTimeoutSec", gameParams_.claimTimeoutSec);
    ExtractTagInt(xmlContent, "maxRounds", gameParams_.maxRounds);
    ExtractTagFloat(xmlContent, "aiThinkMin", gameParams_.aiThinkMin);
    ExtractTagFloat(xmlContent, "aiThinkMax", gameParams_.aiThinkMax);
    ExtractTagBool(xmlContent, "allowChi", gameParams_.allowChi);
    ExtractTagBool(xmlContent, "allowJiaKong", gameParams_.allowJiaKong);

    return true;
}

// ============================================================================
// ParseFanConfig - 解析番型配置区段
// ============================================================================
//
// 解析 <FanConfig> 中的所有 <Fan .../> 条目。
// 支持两种 XML 格式:
//   - 自闭合: <Fan type="0" name="平胡" value="1" enabled="1" />
//   - 闭合:   <Fan type="0" name="平胡" value="1" enabled="1"></Fan>
//
// 解析算法:
//   1. 从当前位置(cursor)查找下一个 "<Fan " 标签
//   2. 查找该标签的结束位置（/> 或 </Fan>，取较早者）
//   3. 提取标签内容字符串
//   4. 从属性字符串中逐个提取 type/name/value/enabled
//   5. 移动 cursor 到标签结束位置之后，继续循环
//
// 属性提取方式:
//   查找 attr="，然后从引号后开始到下一个引号之间提取值。
//   注意: atoi() 会自动忽略尾部的引号字符。
// ============================================================================

bool ConfigLoader::ParseFanConfig(const std::string& xmlContent)
{
    fanEntries_.clear();    // 清空旧数据（支持重复加载）

    std::string::size_type cursor = 0;
    while (true)
    {
        // 步骤1: 查找下一个 <Fan 标签
        std::string::size_type fanStart = xmlContent.find("<Fan ", cursor);
        if (fanStart == std::string::npos) break;   // 没有更多 Fan 条目

        // 步骤2: 查找标签结束位置
        // 支持自闭合 (/>) 和闭合 (</Fan>) 两种格式
        std::string::size_type fanEnd = xmlContent.find("/>", fanStart);
        std::string::size_type fanEnd2 = xmlContent.find("</Fan>", fanStart);
        if (fanEnd == std::string::npos && fanEnd2 == std::string::npos) break;

        // 取较早的结束位置（处理两种格式并存的情况）
        if (fanEnd2 != std::string::npos &&
            (fanEnd == std::string::npos || fanEnd2 < fanEnd))
        {
            fanEnd = fanEnd2;
        }

        // 步骤3: 提取标签内容字符串
        std::string fanTag = xmlContent.substr(fanStart, fanEnd - fanStart + 2);

        FanConfigEntry entry;

        // 步骤4: 从属性字符串中提取各字段

        // type 属性: type="0" → entry.fanType = 0
        std::string::size_type typePos = fanTag.find("type=\"");
        if (typePos != std::string::npos)
        {
            // atoi 从 type=" 后第6个字符开始解析，遇到非数字自动停止
            entry.fanType = atoi(fanTag.c_str() + typePos + 6);
        }

        // name 属性: name="平胡" → entry.name = "平胡"
        std::string::size_type namePos = fanTag.find("name=\"");
        if (namePos != std::string::npos)
        {
            namePos += 6;   // 跳过 name="
            std::string::size_type nameEnd = fanTag.find('"', namePos);
            if (nameEnd != std::string::npos)
            {
                entry.name = fanTag.substr(namePos, nameEnd - namePos);
            }
        }

        // value 属性: value="1" → entry.value = 1
        std::string::size_type valPos = fanTag.find("value=\"");
        if (valPos != std::string::npos)
        {
            entry.value = atoi(fanTag.c_str() + valPos + 7);   // 跳过 value="
        }

        // enabled 属性: enabled="1" → entry.enabled = true
        std::string::size_type enPos = fanTag.find("enabled=\"");
        if (enPos != std::string::npos)
        {
            entry.enabled = (atoi(fanTag.c_str() + enPos + 9) != 0);   // 跳过 enabled="
        }

        fanEntries_.push_back(entry);

        // 步骤5: 移动游标到标签结束位置之后
        cursor = fanEnd + 1;
    }

    return true;
}

// ############################################################################
//
//  第三部分: 配置查询接口
//
//  提供运行时查询番型配置的方法。
//  查询都是只读操作，线程安全。
//
// ############################################################################

// ============================================================================
// IsFanEnabled - 查询番型是否启用
// ============================================================================
//
// 遍历 fanEntries_ 查找匹配的番型。
// 未在配置中出现的番型默认启用（return true）。
//
// 时间复杂度: O(n)，n = fanEntries_.size()
// 由于番型数量很少（≤ 10），线性查找足够高效。
// ============================================================================

bool ConfigLoader::IsFanEnabled(int fanType) const
{
    for (size_t i = 0; i < fanEntries_.size(); ++i)
    {
        if (fanEntries_[i].fanType == fanType)
        {
            return fanEntries_[i].enabled;
        }
    }
    return true;  // 默认启用（配置中未出现 = 未禁用）
}

// ============================================================================
// GetFanValue - 获取番型的番数值
// ============================================================================
//
// 查找优先级:
//   1. 先查 XML 配置 (fanEntries_) → 运营可动态调整
//   2. 未找到则查 FAN_TABLE 默认值 (MahjongDefs.h 中定义)
//   3. 两者都找不到返回 0
//
// 使用场景:
//   GameServer 结算时调用此方法获取番数，
//   而不是直接读 FAN_TABLE，确保 XML 配置生效。
// ============================================================================

int ConfigLoader::GetFanValue(int fanType) const
{
    // 优先使用 XML 配置的值
    for (size_t i = 0; i < fanEntries_.size(); ++i)
    {
        if (fanEntries_[i].fanType == fanType)
        {
            return fanEntries_[i].value;
        }
    }

    // 回退到 FAN_TABLE 默认值
    if (fanType >= 0 && fanType < FanType::FAN_TYPE_COUNT)
    {
        return FAN_TABLE[fanType].value;
    }

    return 0;   // 未知番型
}
