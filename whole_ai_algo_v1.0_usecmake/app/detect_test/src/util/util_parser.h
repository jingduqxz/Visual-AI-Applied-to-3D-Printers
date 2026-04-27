#include <string>
#include <vector>
#include <map>

/**
 * 配置参数解析器
 */

//#define PARSER_GET_VIDEO_SRC()      parser.getInt("video_src", 0)
#define PARSER_GET_VIDEO_PATH()     parser.getStr("video_path", "")
#define PARSER_GET_VIDEO_1_PATH()     parser.getStr("video_path_1", "")
#define PARSER_GET_VIDEO_2_PATH()     parser.getStr("video_path_2", "")
//#define PARSER_GET_IMAGE_WIDTH()    parser.getInt("width", 0)
//#define PARSER_GET_IMAGE_HEIGHT()   parser.getInt("height", 0)
#define PARSER_GET_IMAGE_TYPE()     parser.getInt("img_type", 0)
// #define PARSER_GET_ALGO_TYPE()      parser.getInt("algo_type",0)
#define PARSER_GET_IMAGE_SHOW()     parser.getInt("img_show", 1)
#define PARSER_GET_IMAGE_SAVE()     parser.getInt("img_save", 0)
#define PARSER_GET_VIDEO_CHANGE()     parser.getInt("video_change", 0)
#define PARSER_GET_COLLECT_SPEED()     parser.getInt("collect_speed", 0)

class ParamParser
{
public:
	ParamParser() = default;
	~ParamParser() = default;
public:
    int initFromArgc(int argc, char *argv[]);
    int initFromFile(const char FilePath[]);

    //寻找键值对
    const char *getStr(const char *key, const char Default[]);
    int getInt(const char *key, int Default);
    float getFloat(const char *key, float Default);

    std::vector<std::string> getStrVec(const char *key);
    std::vector<int> getIntVec(const char *key);

private:
    std::map<std::string, std::string> m_KeyValMap;
};

