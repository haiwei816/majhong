// ============================================================================
// MahjongConfig.cpp - XML 配置加载实现
// ============================================================================
// 简易 XML 解析, 不依赖外部库 (TinyXML 等可替换)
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
}

ConfigLoader::~ConfigLoader()
{
}

// ============================================================================
// 简易 XML 标签值提取
// ============================================================================

bool ConfigLoader::ExtractTagInt(const std::string& xml, const std::string& tag, int& outVal)
{
    std::string openTag = "<" + tag + ">";
    std::string closeTag = "</" + tag + ">";

    std::string::size_type start = xml.find(openTag);
    if (start == std::string::npos) return false;
    start += openTag.size();

    std::string::size_type end = xml.find(closeTag, start);
    if (end == std::string::npos) return false;

    std::string val = xml.substr(start, end - start);
    outVal = atoi(val.c_str());
    return true;
}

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

bool ConfigLoader::ExtractTagBool(const std::string& xml, const std::string& tag, bool& outVal)
{
    int val = 0;
    if (!ExtractTagInt(xml, tag, val)) return false;
    outVal = (val != 0);
    return true;
}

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

// ============================================================================
// 加载 XML 文件
// ============================================================================

bool ConfigLoader::LoadFromFile(const char* xmlPath)
{
    FILE* fp = fopen(xmlPath, "rb");
    if (!fp) return false;

    // 获取文件大小
    fseek(fp, 0, SEEK_END);
    long fileSize = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    if (fileSize <= 0 || fileSize > 64 * 1024)  // 最大 64KB
    {
        fclose(fp);
        return false;
    }

    std::string buffer;
    buffer.resize(fileSize);
    size_t readSize = fread(&buffer[0], 1, fileSize, fp);
    fclose(fp);
    buffer.resize(readSize);

    bool ok = ParseGameParams(buffer) && ParseFanConfig(buffer);
    return ok;
}

// ============================================================================
// 解析游戏参数
// ============================================================================

bool ConfigLoader::ParseGameParams(const std::string& xmlContent)
{
    // 查找 <GameParams> 区段
    if (xmlContent.find("<GameParams>") == std::string::npos)
    {
        return true;  // 可选区段, 不存在不算错
    }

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
// 解析番型配置
// ============================================================================

bool ConfigLoader::ParseFanConfig(const std::string& xmlContent)
{
    fanEntries_.clear();

    std::string::size_type cursor = 0;
    while (true)
    {
        std::string::size_type fanStart = xmlContent.find("<Fan ", cursor);
        if (fanStart == std::string::npos) break;

        std::string::size_type fanEnd = xmlContent.find("/>", fanStart);
        std::string::size_type fanEnd2 = xmlContent.find("</Fan>", fanStart);
        if (fanEnd == std::string::npos && fanEnd2 == std::string::npos) break;

        // 取较早的结束位置
        if (fanEnd2 != std::string::npos &&
            (fanEnd == std::string::npos || fanEnd2 < fanEnd))
        {
            fanEnd = fanEnd2;
        }

        std::string fanTag = xmlContent.substr(fanStart, fanEnd - fanStart + 2);

        FanConfigEntry entry;

        // type
        std::string::size_type typePos = fanTag.find("type=\"");
        if (typePos != std::string::npos)
        {
            entry.fanType = atoi(fanTag.c_str() + typePos + 6);
        }

        // name
        std::string::size_type namePos = fanTag.find("name=\"");
        if (namePos != std::string::npos)
        {
            namePos += 6;
            std::string::size_type nameEnd = fanTag.find('"', namePos);
            if (nameEnd != std::string::npos)
            {
                entry.name = fanTag.substr(namePos, nameEnd - namePos);
            }
        }

        // value
        std::string::size_type valPos = fanTag.find("value=\"");
        if (valPos != std::string::npos)
        {
            entry.value = atoi(fanTag.c_str() + valPos + 7);
        }

        // enabled
        std::string::size_type enPos = fanTag.find("enabled=\"");
        if (enPos != std::string::npos)
        {
            entry.enabled = (atoi(fanTag.c_str() + enPos + 9) != 0);
        }

        fanEntries_.push_back(entry);
        cursor = fanEnd + 1;
    }

    return true;
}

// ============================================================================
// 查询接口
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
    return true;  // 默认启用
}

int ConfigLoader::GetFanValue(int fanType) const
{
    for (size_t i = 0; i < fanEntries_.size(); ++i)
    {
        if (fanEntries_[i].fanType == fanType)
        {
            return fanEntries_[i].value;
        }
    }
    // 未配置, 使用默认值
    if (fanType >= 0 && fanType < FanType::FAN_TYPE_COUNT)
    {
        return FAN_TABLE[fanType].value;
    }
    return 0;
}
