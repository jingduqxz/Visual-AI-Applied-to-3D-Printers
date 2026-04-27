#include <string.h>

#include "util_parser.h"


//-----------------------------------------------------------------
//从字符串分离出 键值对
static int SplitKeyVal(char Buf[], char Key[], char Val[])
{
    //#开头的，不解析
    if(Buf[0] == '#')
    {
        return 0;
    }

    //起始--
    char *pStarter = strstr(Buf, "--");
    if(nullptr != pStarter)
    {
        char *pSplit = nullptr;
        char *pSplit1 = strchr(pStarter, '=');
        char *pSplit2 = strchr(pStarter, ' ');

        //选择合适的分隔符
        if(nullptr != pSplit1)
        {
            pSplit = pSplit1;
        }
        else if(nullptr != pSplit2)
        {
            pSplit = pSplit2;
        }

        if(nullptr != pSplit)
        {
            // 过滤 Key 为空（如--=val）
            size_t key_len = (size_t)(pSplit - pStarter - 2);
            if(key_len > 0)
            {
				if(key_len >= 128)
				{
					key_len = 127;
				}	
              	memcpy(Key, pStarter + 2, key_len);
                Key[key_len] = '\0';
            }

            //限制Val长度，避免越界
            size_t val_len = strlen(pSplit + 1);
			if(val_len >= 256)
			{
				val_len = 255;
			}

            strncpy(Val, pSplit + 1, val_len);
            Val[val_len] = '\0';

            //去掉末尾的\r\n
            char *pTmp1 = nullptr, *pTmp2 = nullptr;
            pTmp1 = strrchr(Val, '\r');
            if(nullptr != pTmp1)
            {
                *pTmp1 = 0;
            }

            pTmp2 = strrchr(Val, '\n');
            if(nullptr != pTmp2)
            {
                *pTmp2 = 0;
          	}
        }
    }

    return 0;
}

//标记参数读取
int ParamParser::initFromArgc(int argc, char *argv[])
{
    bool parserDebug = false;

    if(argc <= 2)
    {
        printf("argc=%d. Invalid\r\n", argc);
        return -1;
    }

    for(int Idx = 1; Idx < argc; Idx++)
    {
        char Buf[512] = {0};
        char Key[128] = {0};
        char Val[256] = {0};

        //去除行首的空格
        int ArgLen = static_cast<int>(strlen(argv[Idx]));
        int WriteIdx = 0;
        for(int charIdx = 0; charIdx < ArgLen; charIdx++)
        {
            char Value = argv[Idx][charIdx];
            if(0 == WriteIdx && Value == ' ')
            {
                continue;
            }

            Buf[WriteIdx++] = Value;
        }

        //起始有key标记的并且没有=号的，下一个为val
        if(Buf[0] == '-' && Buf[1] == '-'
           && nullptr == strstr(Buf, "="))
        {
            //进入下一个argc
            Idx++;
            if(Idx >= argc)
            {
                printf("Key=[%s] no val found\r\n", Buf);
                return -1;
            }

            strcat(Buf, " ");
            strcat(Buf, argv[Idx]);
        }

        //--标记符
        SplitKeyVal(Buf, Key, Val);

        if(strlen(Key) > 0 && strlen(Val) > 0)
        {
            m_KeyValMap.insert(std::make_pair(Key, Val));

            if(strcmp(Key, "verbose") == 0 && 1 == atoi(Val))
            {
                parserDebug = true;
            }

            if(parserDebug)
            {
                printf("key=%s val=%s\r\n", Key, Val);
            }
        }
    }

    return 0;
}

int ParamParser::initFromFile(const char FilePath[])
{
    FILE *pFile = fopen(FilePath, "rb");
    if(nullptr == pFile)
    {
        printf("File=%s open failed\r\n", FilePath);
        return -1;
    }

    while(1)
    {
        char Buf[512] = {0};

		if(nullptr == fgets(Buf, sizeof(Buf), pFile))
		{
	    	break;
		}

        char Key[128] = {0};
        char Val[256] = {0};

        //--标记符
        SplitKeyVal(Buf, Key, Val);

        if(strlen(Key) > 0 && strlen(Val) > 0)
        {
            m_KeyValMap.insert(std::make_pair(Key, Val));
        }
    }

    fclose(pFile);
    pFile = nullptr;
    return 0;
}

const char *ParamParser::getStr(const char *key, const char Default[])
{
    auto iter = m_KeyValMap.find(key);
    if(iter == m_KeyValMap.end())
    {
        printf("Key=%s Not Found.\r\n", key);
        return Default;
    }

    return iter->second.c_str();
}

std::vector<std::string> ParamParser::getStrVec(const char *key)
{
    std::vector<std::string> retVec;

    auto iter = m_KeyValMap.find(key);
    if(iter == m_KeyValMap.end())
    {
        printf("Key=%s Not Found.\r\n", key);
        return retVec;
    }

    //按,解析
    std::string tmpStr;
    const char *valStr = iter->second.c_str();
    const int valStrLen = static_cast<int>(strlen(valStr));

    for(int i = 0; i < valStrLen; i++)
    {
        const char curChar = valStr[i];

        if(curChar == ',')
        {
            retVec.push_back(tmpStr);
            tmpStr.clear();
            continue;
        }

        tmpStr.push_back(curChar);
    }

    if(tmpStr.length() > 0)
    {
        retVec.push_back(tmpStr);
        tmpStr.clear();
    }

    return retVec;
}

std::vector<int> ParamParser::getIntVec(const char *key)
{
    std::vector<int> retVec;

    auto iter = m_KeyValMap.find(key);
    if(iter == m_KeyValMap.end())
    {
        printf("Key=%s Not Found.\r\n", key);
        return retVec;
    }

    //按,解析
    std::string tmpStr;
    const char *valStr = iter->second.c_str();
    const int valStrLen = static_cast<int>(strlen(valStr));

    for(int i = 0; i < valStrLen; i++)
    {
        const char curChar = valStr[i];

        if(curChar == ',')
        {
            retVec.push_back(std::stoi(tmpStr));
            tmpStr.clear();
            continue;
        }

        tmpStr.push_back(curChar);
    }

    if(tmpStr.length() > 0)
    {
        retVec.push_back(std::stoi(tmpStr));
        tmpStr.clear();
    }

    return retVec;
}

int ParamParser::getInt(const char *key, int Default)
{
    auto iter = m_KeyValMap.find(key);
    if(iter == m_KeyValMap.end())
    {
        printf("Key=%s Not Found.\r\n", key);
        return Default;
    }

    return atoi(iter->second.c_str());
}
float ParamParser::getFloat(const char *key, float Default)
{
    auto iter = m_KeyValMap.find(key);
    if(iter == m_KeyValMap.end())
    {
        printf("Key=%s Not Found.\r\n", key);
        return Default;
    }

    return (float)atof(iter->second.c_str());
}

