// ============================================================================
// MahjongConfig.cpp - XML 配置加载实现
// ============================================================================
// 简易 XML 解析, 不依赖外部库 (TinyXML 等可替换)
// C++98 严格模式
// ============================================================================

#include "MahjongConfig.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>

// ============================================================================
// 构造/析构
// ============================================================================

ConfigLoader::ConfigLoader()
    : fanEntryCount_(0)
{
}

ConfigLoader::~ConfigLoader()
{
}

// ============================================================================
// 简易 XML 标签值提取
// ============================================================================

bool ConfigLoader::ExtractTagInt(const char* xml, const char* tag, int& outVal)
{
    char openTag[64];
    char closeTag[64];
    snprintf(openTag, sizeof(openTag), "<%s>", tag);
    snprintf(closeTag, sizeof(closeTag), "</%s>", tag);

    const char* start = strstr(xml, openTag);
    if (!start) return false;
    start += strlen(openTag);

    const char* end = strstr(start, closeTag);
    if (!end) return false;

    char buf[32];
    int len = (int)(end - start);
    if (len <= 0 || len >= (int)sizeof(buf)) return false;
    memcpy(buf, start, len);
    buf[len] = '\0';

    outVal = atoi(buf);
    return true;
}

bool ConfigLoader::ExtractTagFloat(const char* xml, const char* tag, float& outVal)
{
    char openTag[64];
    char closeTag[64];
    snprintf(openTag, sizeof(openTag), "<%s>", tag);
    snprintf(closeTag, sizeof(closeTag), "</%s>", tag);

    const char* start = strstr(xml, openTag);
    if (!start) return false;
    start += strlen(openTag);

    const char* end = strstr(start, closeTag);
    if (!end) return false;

    char buf[32];
    int len = (int)(end - start);
    if (len <= 0 || len >= (int)sizeof(buf)) return false;
    memcpy(buf, start, len);
    buf[len] = '\0';

    outVal = (float)atof(buf);
    return true;
}

bool ConfigLoader::ExtractTagBool(const char* xml, const char* tag, bool& outVal)
{
    int val = 0;
    if (!ExtractTagInt(xml, tag, val)) return false;
    outVal = (val != 0);
    return true;
}

bool ConfigLoader::ExtractTagStr(const char* xml, const char* tag, char* outStr, int maxLen)
{
    char openTag[64];
    char closeTag[64];
    snprintf(openTag, sizeof(openTag), "<%s>", tag);
    snprintf(closeTag, sizeof(closeTag), "</%s>", tag);

    const char* start = strstr(xml, openTag);
    if (!start) return false;
    start += strlen(openTag);

    const char* end = strstr(start, closeTag);
    if (!end) return false;

    int len = (int)(end - start);
    if (len <= 0 || len >= maxLen) return false;
    memcpy(outStr, start, len);
    outStr[len] = '\0';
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

    char* buffer = (char*)malloc(fileSize + 1);
    if (!buffer)
    {
        fclose(fp);
        return false;
    }

    size_t readSize = fread(buffer, 1, fileSize, fp);
    fclose(fp);
    buffer[readSize] = '\0';

    bool ok = ParseGameParams(buffer) && ParseFanConfig(buffer);

    free(buffer);
    return ok;
}

// ============================================================================
// 解析游戏参数
// ============================================================================

bool ConfigLoader::ParseGameParams(const char* xmlContent)
{
    // 查找 <GameParams> 区段
    const char* section = strstr(xmlContent, "<GameParams>");
    if (!section) return true;  // 可选区段, 不存在不算错

    ExtractTagInt(section, "baseScore", gameParams_.baseScore);
    ExtractTagInt(section, "initialScore", gameParams_.initialScore);
    ExtractTagInt(section, "turnTimeoutSec", gameParams_.turnTimeoutSec);
    ExtractTagInt(section, "claimTimeoutSec", gameParams_.claimTimeoutSec);
    ExtractTagInt(section, "maxRounds", gameParams_.maxRounds);
    ExtractTagFloat(section, "aiThinkMin", gameParams_.aiThinkMin);
    ExtractTagFloat(section, "aiThinkMax", gameParams_.aiThinkMax);
    ExtractTagBool(section, "allowChi", gameParams_.allowChi);
    ExtractTagBool(section, "allowJiaKong", gameParams_.allowJiaKong);

    return true;
}

// ============================================================================
// 解析番型配置
// ============================================================================

bool ConfigLoader::ParseFanConfig(const char* xmlContent)
{
    fanEntryCount_ = 0;

    const char* cursor = xmlContent;
    while (fanEntryCount_ < MAX_FAN_ENTRIES)
    {
        const char* fanStart = strstr(cursor, "<Fan ");
        if (!fanStart) break;

        const char* fanEnd = strstr(fanStart, "/>");
        if (!fanEnd) fanEnd = strstr(fanStart, "</Fan>");
        if (!fanEnd) break;

        // 提取 attributes: type="0" name="平胡" value="1" enabled="1"
        FanConfigEntry& entry = fanEntries_[fanEntryCount_];

        // type
        const char* typeAttr = strstr(fanStart, "type=\"");
        if (typeAttr && typeAttr < fanEnd)
        {
            entry.fanType = atoi(typeAttr + 6);
        }

        // name
        const char* nameAttr = strstr(fanStart, "name=\"");
        if (nameAttr && nameAttr < fanEnd)
        {
            nameAttr += 6;
            const char* nameEnd = strchr(nameAttr, '"');
            if (nameEnd)
            {
                int len = (int)(nameEnd - nameAttr);
                if (len >= (int)sizeof(entry.name)) len = sizeof(entry.name) - 1;
                memcpy(entry.name, nameAttr, len);
                entry.name[len] = '\0';
            }
        }

        // value
        const char* valAttr = strstr(fanStart, "value=\"");
        if (valAttr && valAttr < fanEnd)
        {
            entry.value = atoi(valAttr + 7);
        }

        // enabled
        const char* enAttr = strstr(fanStart, "enabled=\"");
        if (enAttr && enAttr < fanEnd)
        {
            entry.enabled = (atoi(enAttr + 9) != 0);
        }

        ++fanEntryCount_;
        cursor = fanEnd + 1;
    }

    return true;
}

// ============================================================================
// 查询接口
// ============================================================================

bool ConfigLoader::IsFanEnabled(int fanType) const
{
    for (int i = 0; i < fanEntryCount_; ++i)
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
    for (int i = 0; i < fanEntryCount_; ++i)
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
