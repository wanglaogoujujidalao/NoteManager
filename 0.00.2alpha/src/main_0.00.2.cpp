#define UNICODE
#define _UNICODE

#include <windows.h>
#include <gdiplus.h>
#include <commdlg.h>
#include <string>
#include <iostream>
#include <vector>
#include <fstream>
#include <sstream>
#include <map>
#include <algorithm>
#include <cstdio>
#include <winhttp.h>
#include <tchar.h>
#include <random>
#include "json.hpp"

using namespace Gdiplus;
using json = nlohmann::json;

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "comdlg32.lib")

// 窗口类名
const wchar_t* CLASS_NAME = L"MultiFunctionTextProcessor";

// 全局变量
std::string g_currentModule = "file_system";

// 文件系统模块相关
std::string g_fileSystemPath = "data.md";

// 图形相关全局变量
HBITMAP g_hBitmap = NULL;
HDC g_memDC = NULL;

// 纠错系统模块相关
std::string g_errorInputPath = "data.md";
std::string g_errorOutputPath = "error_report.md";
std::string g_apiKey = "87110e6d246f4c36b3d0548477a0096f.8ubwdHBEfbSIQP5h";
std::vector<std::string> g_errorLines;

// 网络通信和AI模块相关
std::string g_ocrInputPath = "input.png";
std::string g_ocrOutputPath = "output.md";
std::string g_ocrApiKey = "81f56cf9df0940e2876e3faaf9a376fa.1quSL5EjKva104bj";
std::string g_manualInputText = "";

// 日志记录函数声明
void writeLog(const std::string& message);

// 排序和频率统计模块相关
std::map<std::string, int> g_frequencyMap;
std::vector<std::pair<std::string, int>> g_sortedFrequency;

// 无对照识别模块相关
std::vector<int> g_singleLines;
std::vector<std::string> g_singleContents;

// 随机测试模块相关
struct Question {
    std::string first;
    std::string second;
    std::string third;
};

std::vector<Question> g_questions;
int g_score = 0;
int g_mode = 1;
std::string g_currentQuestion;
std::string g_correctAnswer;
bool g_isFirstColumn;
bool g_questionSubmitted = false;

// 图片分割功能相关
std::string g_pngInputPath;
std::string g_pngOutputPath;
int g_inputSeqNum = 0; // 当前输入文件序号
int g_outputSeqNum = 0; // 当前输出文件序号

// 从文件名中提取序号（六位纯数字）
int ExtractSeqNum(const std::string& fileName) {
    if (fileName.length() >= 6) {
        std::string numStr = fileName.substr(fileName.length() - 6, 6);
        // 检查是否都是数字
        bool allDigits = true;
        for (char c : numStr) {
            if (!isdigit(c)) {
                allDigits = false;
                break;
            }
        }
        if (allDigits) {
            return atoi(numStr.c_str());
        }
    }
    return -1;
}

// 从文件名中提取输出序号（字母o+六位数字）
int ExtractOutputSeqNum(const std::string& fileName) {
    if (fileName.length() >= 7 && fileName[0] == 'o') {
        std::string numStr = fileName.substr(1, 6);
        // 检查是否都是数字
        bool allDigits = true;
        for (char c : numStr) {
            if (!isdigit(c)) {
                allDigits = false;
                break;
            }
        }
        if (allDigits) {
            return atoi(numStr.c_str());
        }
    }
    return -1;
}

// 检测输出文件夹中的最大序号
int FindMaxOutputSeqNum(const std::string& outputDir) {
    int maxSeq = -1;
    
    WIN32_FIND_DATAA findData;
    std::string searchPath = outputDir + "\\*.png";
    HANDLE hFind = FindFirstFileA(searchPath.c_str(), &findData);
    
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if (!(findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                std::string fileName = findData.cFileName;
                // 移除扩展名
                size_t dotPos = fileName.find_last_of('.');
                if (dotPos != std::string::npos) {
                    fileName = fileName.substr(0, dotPos);
                }
                int seq = ExtractOutputSeqNum(fileName);
                if (seq > maxSeq) {
                    maxSeq = seq;
                }
            }
        } while (FindNextFileA(hFind, &findData) != 0);
        FindClose(hFind);
    }
    
    return maxSeq;
}

// 生成输入文件路径（六位数字）
std::string GenerateInputPath(const std::string& baseDir, int seqNum) {
    char seqStr[7];
    sprintf(seqStr, "%06d", seqNum);
    return baseDir + "\\" + seqStr + ".png";
}

// 生成输出文件路径（字母o+六位数字）
std::string GenerateOutputPath(const std::string& baseDir, int seqNum) {
    char seqStr[7];
    sprintf(seqStr, "%06d", seqNum);
    return baseDir + "\\o" + seqStr + ".png";
}

// 检查文件是否存在
bool FileExists(const std::string& path) {
    FILE* file = fopen(path.c_str(), "r");
    if (file) {
        fclose(file);
        return true;
    }
    return false;
}

// 查找输入文件夹中序号最小的文件
std::string FindMinSeqFile(const std::string& inputDir) {
    int minSeq = 999999;
    std::string minPath = "";
    
    WIN32_FIND_DATAA findData;
    std::string searchPath = inputDir + "\\*.png";
    HANDLE hFind = FindFirstFileA(searchPath.c_str(), &findData);
    
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if (!(findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                std::string fileName = findData.cFileName;
                // 移除扩展名
                size_t dotPos = fileName.find_last_of('.');
                if (dotPos != std::string::npos) {
                    fileName = fileName.substr(0, dotPos);
                }
                int seq = ExtractSeqNum(fileName);
                if (seq >= 0 && seq < minSeq) {
                    minSeq = seq;
                    minPath = inputDir + "\\" + findData.cFileName;
                }
            }
        } while (FindNextFileA(hFind, &findData) != 0);
        FindClose(hFind);
    }
    
    return minPath;
}

// 从paths.txt文件中读取输入和输出路径
void ReadPathsFromFile() {
    FILE* file = fopen("paths.txt", "r");
    if (file) {
        char buffer[260];
        
        // 读取第一行作为输入路径
        if (fgets(buffer, sizeof(buffer), file)) {
            // 移除换行符
            buffer[strcspn(buffer, "\n")] = 0;
            g_pngInputPath = std::string(buffer);
        }
        
        // 读取第二行作为输出路径
        if (fgets(buffer, sizeof(buffer), file)) {
            // 移除换行符
            buffer[strcspn(buffer, "\n")] = 0;
            g_pngOutputPath = std::string(buffer);
        }
        
        fclose(file);
        writeLog("成功读取paths.txt文件中的路径配置");
        
        // 初始化序号
        if (!g_pngInputPath.empty()) {
            // 判断输入路径是文件还是文件夹
            bool isFile = false;
            FILE* testFile = fopen(g_pngInputPath.c_str(), "r");
            if (testFile) {
                fclose(testFile);
                isFile = true;
            }
            
            std::string inputDir = g_pngInputPath;
            if (isFile) {
                // 如果是文件，提取目录
                size_t lastSlash = g_pngInputPath.find_last_of("\\/");
                if (lastSlash != std::string::npos) {
                    inputDir = g_pngInputPath.substr(0, lastSlash);
                }
            }
            
            // 查找序号最小的文件
            std::string minSeqFile = FindMinSeqFile(inputDir);
            if (!minSeqFile.empty()) {
                g_pngInputPath = minSeqFile;
                // 从输入路径中提取序号
                std::string inputFileName = minSeqFile.substr(minSeqFile.find_last_of("\\/") + 1);
                size_t dotPos = inputFileName.find_last_of('.');
                if (dotPos != std::string::npos) {
                    inputFileName = inputFileName.substr(0, dotPos);
                }
                int seq = ExtractSeqNum(inputFileName);
                if (seq >= 0) {
                    g_inputSeqNum = seq;
                }
            }
            
            // 从输出文件夹中查找最大序号
            if (!g_pngOutputPath.empty()) {
                int maxOutputSeq = FindMaxOutputSeqNum(g_pngOutputPath);
                if (maxOutputSeq >= 0) {
                    g_outputSeqNum = maxOutputSeq + 1;
                } else {
                    g_outputSeqNum = 0;
                }
            }
        }
    } else {
        writeLog("未找到paths.txt文件，使用默认路径");
    }
}

// 初始化GDI+
ULONG_PTR InitializeGDIPlus() {
    GdiplusStartupInput gdiplusStartupInput;
    ULONG_PTR gdiplusToken;
    GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, NULL);
    return gdiplusToken;
}

// 关闭GDI+
void ShutdownGDIPlus(ULONG_PTR gdiplusToken) {
    GdiplusShutdown(gdiplusToken);
}

// 获取编码器CLSID
int GetEncoderClsid(const WCHAR* format, CLSID* pClsid) {
    UINT num = 0;          // 编码器数量
    UINT size = 0;         // 所需缓冲区大小
    
    ImageCodecInfo* pImageCodecInfo = NULL;
    
    GetImageEncodersSize(&num, &size);
    if (size == 0) {
        return -1;  // 失败
    }
    
    pImageCodecInfo = (ImageCodecInfo*)(malloc(size));
    if (pImageCodecInfo == NULL) {
        return -1;  // 失败
    }
    
    GetImageEncoders(num, size, pImageCodecInfo);
    
    for (UINT j = 0; j < num; j++) {
        if (wcscmp(pImageCodecInfo[j].MimeType, format) == 0) {
            *pClsid = pImageCodecInfo[j].Clsid;
            free(pImageCodecInfo);
            return j;  // 成功
        }
    }
    
    free(pImageCodecInfo);
    return -1;  // 失败
}

// 将std::string转换为std::wstring
std::wstring StringToWString(const std::string& str) {
    int size_needed = MultiByteToWideChar(CP_ACP, 0, str.c_str(), -1, NULL, 0);
    std::wstring wstr(size_needed, 0);
    MultiByteToWideChar(CP_ACP, 0, str.c_str(), -1, &wstr[0], size_needed);
    return wstr;
}

// 宽字符串转窄字符串
std::string WStringToString(const std::wstring& wstr) {
    int size_needed = WideCharToMultiByte(CP_ACP, 0, wstr.c_str(), -1, NULL, 0, NULL, NULL);
    std::string str(size_needed, 0);
    WideCharToMultiByte(CP_ACP, 0, wstr.c_str(), -1, &str[0], size_needed, NULL, NULL);
    return str;
}

// 辅助函数：判断字符串是否包含中文字符
bool isChinese(const std::string& str) {
    for (char c : str) {
        if (static_cast<unsigned char>(c) > 127) {
            return true;
        }
    }
    return false;
}

// 辅助函数：检测字符串是否为日期格式（yyyy-mm-dd）
bool isDate(const std::string& str) {
    if (str.length() != 10) {
        return false;
    }
    if (str[4] != '-' || str[7] != '-') {
        return false;
    }
    for (int i = 0; i < 10; i++) {
        if (i == 4 || i == 7) continue;
        if (!isdigit(str[i])) {
            return false;
        }
    }
    return true;
}

// 文件系统类
class FileSystem {
private:
    std::string file_path;
    int getNextId();

public:
    FileSystem(const std::string& path);
    ~FileSystem();
    
    bool addData(const std::string& date, const std::string& chinese, const std::string& english);
    bool addDataAuto(const std::string& content);
    std::vector<std::vector<std::string>> readAllData();
    std::vector<std::string> readDataById(int id);
    bool updateData(int id, const std::string& date, const std::string& chinese, const std::string& english);
    bool deleteData(int id);
    int getDataCount();
};

// FileSystem类实现
FileSystem::FileSystem(const std::string& path) : file_path(path) {
    std::ifstream infile(file_path);
    if (!infile.good()) {
        std::ofstream outfile(file_path);
        if (outfile.is_open()) {
            outfile.close();
        }
    }
    infile.close();
}

FileSystem::~FileSystem() {
}

int FileSystem::getNextId() {
    std::ifstream infile(file_path);
    if (!infile.is_open()) {
        return 1;
    }
    
    int max_id = 0;
    std::string line;
    while (std::getline(infile, line)) {
        if (!line.empty()) {
            std::istringstream iss(line);
            int id;
            char separator;
            if (iss >> id >> separator) {
                if (id > max_id) {
                    max_id = id;
                }
            }
        }
    }
    infile.close();
    return max_id + 1;
}

bool FileSystem::addData(const std::string& date, const std::string& chinese, const std::string& english) {
    std::ofstream outfile(file_path, std::ios::app);
    if (!outfile.is_open()) {
        return false;
    }
    
    int id = getNextId();
    outfile << id << " " << date << " " << chinese << " " << english << std::endl;
    outfile.close();
    return true;
}

bool FileSystem::addDataAuto(const std::string& content) {
    std::ofstream outfile(file_path, std::ios::app);
    if (!outfile.is_open()) {
        return false;
    }
    
    int id = getNextId();
    std::string date = "";
    std::string actualContent = content;
    
    if (content.length() >= 10) {
        std::string potentialDate = content.substr(0, 10);
        if (isDate(potentialDate)) {
            date = potentialDate;
            if (content.length() > 10) {
                actualContent = content.substr(11);
            } else {
                actualContent = "";
            }
        }
    }
    
    if (isChinese(actualContent)) {
        outfile << id << " " << date << " " << actualContent << " " << std::endl;
    } else {
        outfile << id << " " << date << " " << " " << actualContent << std::endl;
    }
    outfile.close();
    return true;
}

std::vector<std::vector<std::string>> FileSystem::readAllData() {
    std::vector<std::vector<std::string>> data;
    std::ifstream infile(file_path);
    if (!infile.is_open()) {
        return data;
    }
    
    std::string line;
    while (std::getline(infile, line)) {
        if (!line.empty()) {
            std::istringstream iss(line);
            std::string id_str, date, chinese, english;
            if (iss >> id_str >> date >> chinese >> english) {
                std::vector<std::string> row;
                row.push_back(id_str);
                row.push_back(date);
                row.push_back(chinese);
                row.push_back(english);
                data.push_back(row);
            }
        }
    }
    infile.close();
    return data;
}

std::vector<std::string> FileSystem::readDataById(int id) {
    std::vector<std::string> data;
    std::ifstream infile(file_path);
    if (!infile.is_open()) {
        return data;
    }
    
    std::string line;
    while (std::getline(infile, line)) {
        if (!line.empty()) {
            std::istringstream iss(line);
            int current_id;
            std::string date, chinese, english;
            if (iss >> current_id >> date >> chinese >> english) {
                if (current_id == id) {
                    data.push_back(std::to_string(current_id));
                    data.push_back(date);
                    data.push_back(chinese);
                    data.push_back(english);
                    break;
                }
            }
        }
    }
    infile.close();
    return data;
}

bool FileSystem::updateData(int id, const std::string& date, const std::string& chinese, const std::string& english) {
    std::ifstream infile(file_path);
    if (!infile.is_open()) {
        return false;
    }
    
    std::vector<std::string> lines;
    std::string line;
    bool found = false;
    
    while (std::getline(infile, line)) {
        if (!line.empty()) {
            std::istringstream iss(line);
            int current_id;
            std::string current_date, current_chinese, current_english;
            if (iss >> current_id >> current_date >> current_chinese >> current_english) {
                if (current_id == id) {
                    lines.push_back(std::to_string(id) + " " + date + " " + chinese + " " + english);
                    found = true;
                } else {
                    lines.push_back(line);
                }
            } else {
                lines.push_back(line);
            }
        } else {
            lines.push_back(line);
        }
    }
    infile.close();
    
    if (!found) {
        return false;
    }
    
    std::ofstream outfile(file_path);
    if (!outfile.is_open()) {
        return false;
    }
    
    for (const auto& l : lines) {
        outfile << l << std::endl;
    }
    outfile.close();
    return true;
}

bool FileSystem::deleteData(int id) {
    std::ifstream infile(file_path);
    if (!infile.is_open()) {
        return false;
    }
    
    std::vector<std::string> lines;
    std::string line;
    bool found = false;
    
    while (std::getline(infile, line)) {
        if (!line.empty()) {
            std::istringstream iss(line);
            int current_id;
            std::string date, chinese, english;
            if (iss >> current_id >> date >> chinese >> english) {
                if (current_id != id) {
                    lines.push_back(line);
                } else {
                    found = true;
                }
            } else {
                lines.push_back(line);
            }
        } else {
            lines.push_back(line);
        }
    }
    infile.close();
    
    if (!found) {
        return false;
    }
    
    std::ofstream outfile(file_path);
    if (!outfile.is_open()) {
        return false;
    }
    
    for (const auto& l : lines) {
        outfile << l << std::endl;
    }
    outfile.close();
    return true;
}

int FileSystem::getDataCount() {
    int count = 0;
    std::ifstream infile(file_path);
    if (!infile.is_open()) {
        return 0;
    }
    
    std::string line;
    while (std::getline(infile, line)) {
        if (!line.empty()) {
            count++;
        }
    }
    infile.close();
    return count;
}

// 文本处理相关函数
struct ContentInfo {
    int count;
    std::vector<int> lineNumbers;
};

void parseLine(const std::string& line, std::string& contentPart) {
    std::istringstream iss(line);
    std::string token;
    
    if (!(iss >> token)) {
        contentPart.clear();
        return;
    }
    
    std::vector<std::string> parts;
    while (iss >> token) {
        parts.push_back(token);
    }
    
    contentPart.clear();
    for (size_t i = 0; i < parts.size(); i++) {
        if (i > 0) contentPart += " ";
        contentPart += parts[i];
    }
}

void outputResults(const std::map<std::string, ContentInfo>& contentMap, const std::string& filename) {
    std::ofstream outFile(filename);
    if (!outFile) {
        return;
    }

    for (const auto& entry : contentMap) {
        outFile << "相同内容: " << entry.first << " | 出现次数: " << entry.second.count << " | 行号: ";
        for (size_t i = 0; i < entry.second.lineNumbers.size(); i++) {
            if (i > 0) outFile << ", ";
            outFile << entry.second.lineNumbers[i];
        }
        outFile << std::endl;
    }

    outFile.close();
}

void outputSortedResults(const std::map<std::string, ContentInfo>& contentMap, const std::string& filename) {
    std::vector<std::pair<std::string, ContentInfo>> sortedContent(contentMap.begin(), contentMap.end());
    std::sort(sortedContent.begin(), sortedContent.end(), [](const std::pair<std::string, ContentInfo>& a, const std::pair<std::string, ContentInfo>& b) {
        return a.second.count > b.second.count;
    });

    std::ofstream outFile(filename);
    if (!outFile) {
        return;
    }

    for (const auto& entry : sortedContent) {
        outFile << "相同内容: " << entry.first << " | 出现次数: " << entry.second.count << " | 行号: ";
        for (size_t i = 0; i < entry.second.lineNumbers.size(); i++) {
            if (i > 0) outFile << ", ";
            outFile << entry.second.lineNumbers[i];
        }
        outFile << std::endl;
    }

    outFile.close();
}

// 无对照识别函数
bool hasChinese(const std::string& str) {
    for (char c : str) {
        if (static_cast<unsigned char>(c) >= 0xe0) {
            return true;
        }
    }
    return false;
}

bool hasEnglish(const std::string& str) {
    for (char c : str) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
            return true;
        }
    }
    return false;
}

// 纠错系统相关函数
void setup_console() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
}

std::vector<std::string> read_file_lines(const std::string& filename) {
    std::vector<std::string> lines;
    std::ifstream file(filename, std::ios::in);
    if (!file) {
        return lines;
    }

    std::string line;
    while (std::getline(file, line)) {
        lines.push_back(line);
    }
    file.close();

    return lines;
}

void write_file(const std::string& filename, const std::string& content) {
    std::ofstream file(filename);
    if (!file) {
        return;
    }

    file << content;
    file.close();
}

std::string send_post_request(const std::string& url, const std::string& data, const std::string& api_key) {
    std::string response;
    
    URL_COMPONENTS urlComponents;
    ZeroMemory(&urlComponents, sizeof(urlComponents));
    urlComponents.dwStructSize = sizeof(urlComponents);
    
    wchar_t scheme[10] = {0};
    urlComponents.lpszScheme = scheme;
    urlComponents.dwSchemeLength = ARRAYSIZE(scheme);
    
    wchar_t host[256] = {0};
    urlComponents.lpszHostName = host;
    urlComponents.dwHostNameLength = ARRAYSIZE(host);
    
    urlComponents.nPort = 0;
    
    wchar_t path[256] = {0};
    urlComponents.lpszUrlPath = path;
    urlComponents.dwUrlPathLength = ARRAYSIZE(path);
    
    std::wstring wideUrl(url.begin(), url.end());
    if (!WinHttpCrackUrl(wideUrl.c_str(), wideUrl.length(), 0, &urlComponents)) {
        writeLog("URL解析失败: " + std::to_string(GetLastError()));
        return response;
    }
    
    HINTERNET hSession = WinHttpOpen(L"Error-Correction-Client/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) {
        writeLog("会话创建失败: " + std::to_string(GetLastError()));
        return response;
    }
    
    HINTERNET hConnect = WinHttpConnect(hSession, urlComponents.lpszHostName, urlComponents.nPort, 0);
    if (!hConnect) {
        writeLog("连接失败: " + std::to_string(GetLastError()));
        WinHttpCloseHandle(hSession);
        return response;
    }
    
    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"POST", urlComponents.lpszUrlPath, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, urlComponents.nPort == 443 ? WINHTTP_FLAG_SECURE : 0);
    if (!hRequest) {
        writeLog("请求创建失败: " + std::to_string(GetLastError()));
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return response;
    }
    
    std::wstring authHeader = L"Authorization: Bearer " + std::wstring(api_key.begin(), api_key.end());
    std::wstring contentType = L"Content-Type: application/json";
    
    if (!WinHttpAddRequestHeaders(hRequest, authHeader.c_str(), authHeader.length(), WINHTTP_ADDREQ_FLAG_ADD)) {
        writeLog("添加认证头失败: " + std::to_string(GetLastError()));
    }
    
    if (!WinHttpAddRequestHeaders(hRequest, contentType.c_str(), contentType.length(), WINHTTP_ADDREQ_FLAG_ADD)) {
        writeLog("添加内容类型头失败: " + std::to_string(GetLastError()));
    }
    
    if (!WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, (LPVOID)data.c_str(), data.length(), data.length(), 0)) {
        writeLog("发送请求失败: " + std::to_string(GetLastError()));
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return response;
    }
    
    if (!WinHttpReceiveResponse(hRequest, NULL)) {
        writeLog("接收响应失败: " + std::to_string(GetLastError()));
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return response;
    }
    
    DWORD bytesRead;
    CHAR buffer[4096];
    do {
        if (!WinHttpReadData(hRequest, buffer, sizeof(buffer), &bytesRead)) {
            writeLog("读取响应数据失败: " + std::to_string(GetLastError()));
            break;
        }
        if (bytesRead > 0) {
            response.append(buffer, bytesRead);
        }
    } while (bytesRead > 0);
    
    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    
    return response;
}

std::string build_ai_request(const std::vector<std::string>& lines, int start_line, int end_line) {
    json payload;
    payload["model"] = "glm-4.7-flash";
    
    std::string prompt = "请检查以下中文与英文的对照是否正确。每行格式为：中文|||英文。\n";
    prompt += "对于每行，只需要判断正确或不正确，不需要解释原因。\n";
    prompt += "返回格式应为：不正确的行号：+ 所有行号，用空格分隔\n\n";
    
    for (int i = start_line; i <= end_line && i < lines.size(); i++) {
        prompt += std::to_string(i + 1) + ": " + lines[i] + "\n";
    }
    
    payload["messages"] = json::array();
    payload["messages"].push_back({{"role", "user"}, {"content", prompt}});
    payload["temperature"] = 0.3;
    payload["max_tokens"] = 2000;
    
    return payload.dump();
}

void create_directory(const std::string& path) {
    CreateDirectoryA(path.c_str(), NULL);
}

std::vector<int> parse_ai_response(const std::string& response, int start_line, int end_line) {
    std::vector<int> error_lines;
    
    try {
        json json_response = json::parse(response);
        
        if (json_response.contains("error")) {
            return error_lines;
        }
        
        if (json_response.contains("choices")) {
            for (const auto& choice : json_response["choices"]) {
                if (choice.contains("message") && choice["message"].contains("content")) {
                    std::string content = choice["message"]["content"];
                    
                    std::string marker = "不正确的行号：";
                    size_t marker_pos = content.find(marker);
                    if (marker_pos != std::string::npos) {
                        std::string line_numbers_str = content.substr(marker_pos + marker.length());
                        
                        size_t pos = 0;
                        while (pos < line_numbers_str.size()) {
                            while (pos < line_numbers_str.size() && std::isspace(line_numbers_str[pos])) {
                                pos++;
                            }
                            
                            size_t num_start = pos;
                            while (pos < line_numbers_str.size() && std::isdigit(line_numbers_str[pos])) {
                                pos++;
                            }
                            
                            if (pos > num_start) {
                                std::string num_str = line_numbers_str.substr(num_start, pos - num_start);
                                try {
                                    int line_num = std::stoi(num_str);
                                    if (line_num >= start_line + 1 && line_num <= end_line + 1) {
                                        error_lines.push_back(line_num);
                                    }
                                } catch (...) {
                                }
                            }
                        }
                    }
                }
            }
        }
        
    } catch (const json::parse_error& e) {
    }
    
    return error_lines;
}

std::string get_current_directory() {
    char buffer[MAX_PATH];
    GetCurrentDirectoryA(MAX_PATH, buffer);
    return std::string(buffer);
}

// 添加日志记录函数
void writeLog(const std::string& message) {
    std::string logFile = "system.log";
    std::ofstream log(logFile, std::ios::app);
    if (log.is_open()) {
        time_t now = time(0);
        struct tm* timeinfo = localtime(&now);
        char timestamp[20];
        strftime(timestamp, 20, "%Y-%m-%d %H:%M:%S", timeinfo);
        log << "[" << timestamp << "] " << message << std::endl;
        log.close();
    }
}

void write_error_lines(const std::vector<int>& error_lines) {
    std::string temp_dir = get_current_directory() + "\\temp";
    create_directory(temp_dir);
    
    std::string file_path = temp_dir + "\\fault.md";
    std::ofstream file(file_path, std::ios::app);
    if (!file) {
        return;
    }
    
    for (int line_num : error_lines) {
        file << line_num << "\n";
    }
    
    file.close();
}

void clear_error_lines() {
    std::string temp_dir = get_current_directory() + "\\temp";
    std::string file_path = temp_dir + "\\fault.md";
    std::ofstream file(file_path, std::ios::trunc);
    if (!file) {
        return;
    }
    file.close();
}

// 网络通信和AI相关函数
std::string base64_encode(const std::vector<unsigned char>& input) {
    static const std::string base64_chars =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "abcdefghijklmnopqrstuvwxyz"
        "0123456789+/";

    std::string ret;
    int i = 0;
    int j = 0;
    unsigned char char_array_3[3];
    unsigned char char_array_4[4];
    size_t in_len = input.size();
    size_t index = 0;

    while (index < in_len) {
        char_array_3[i++] = input[index++];
        if (i == 3) {
            char_array_4[0] = (char_array_3[0] & 0xfc) >> 2;
            char_array_4[1] = ((char_array_3[0] & 0x03) << 4) + ((char_array_3[1] & 0xf0) >> 4);
            char_array_4[2] = ((char_array_3[1] & 0x0f) << 2) + ((char_array_3[2] & 0xc0) >> 6);
            char_array_4[3] = char_array_3[2] & 0x3f;

            for (i = 0; (i < 4); i++)
                ret += base64_chars[char_array_4[i]];
            i = 0;
        }
    }

    if (i) {
        for (j = i; j < 3; j++)
            char_array_3[j] = '\0';

        char_array_4[0] = (char_array_3[0] & 0xfc) >> 2;
        char_array_4[1] = ((char_array_3[0] & 0x03) << 4) + ((char_array_3[1] & 0xf0) >> 4);
        char_array_4[2] = ((char_array_3[1] & 0x0f) << 2) + ((char_array_3[2] & 0xc0) >> 6);
        char_array_4[3] = char_array_3[2] & 0x3f;

        for (j = 0; (j < i + 1); j++)
            ret += base64_chars[char_array_4[j]];

        while ((i++ < 3))
            ret += '=';
    }

    return ret;
}

std::vector<unsigned char> read_file(const std::string& filename) {
    std::ifstream file(filename, std::ios::binary);
    if (!file) {
        return {};
    }

    file.seekg(0, std::ios::end);
    std::streampos file_size = file.tellg();
    file.seekg(0, std::ios::beg);

    std::vector<unsigned char> buffer(file_size);
    file.read(reinterpret_cast<char*>(buffer.data()), file_size);

    return buffer;
}

std::string get_file_type(const std::string& filename) {
    size_t dot_pos = filename.find_last_of('.');
    if (dot_pos == std::string::npos) {
        return "";
    }
    std::string extension = filename.substr(dot_pos + 1);
    
    for (char& c : extension) {
        c = tolower(c);
    }
    
    if (extension == "png") {
        return "image/png";
    } else if (extension == "jpg" || extension == "jpeg") {
        return "image/jpeg";
    } else if (extension == "pdf") {
        return "application/pdf";
    }
    return "";
}

// 处理PNG文件
bool ProcessPNG(const std::string& inputPath, const std::string& outputDir) {
    // 生成输出文件名
    std::string actualOutputPath = GenerateOutputPath(outputDir, g_outputSeqNum);
    
    // 转换路径为宽字符
    std::wstring wInputPath = StringToWString(inputPath);
    std::wstring wOutputPath = StringToWString(actualOutputPath);
    
    // 初始化GDI+
    ULONG_PTR gdiplusToken = InitializeGDIPlus();
    bool success = false;
    
    try {
        // 加载输入图像
        Image* image = new Image(wInputPath.c_str());
        if (image->GetLastStatus() != Ok) {
            writeLog("Error loading input image: " + inputPath);
            delete image;
            ShutdownGDIPlus(gdiplusToken);
            return false;
        }
        
        // 获取图像尺寸
        int imageWidth = image->GetWidth();
        int imageHeight = image->GetHeight();
        
        // 创建输出位图（这里使用整个图像，实际应用中可以根据需要指定区域）
        Bitmap* outputBitmap = new Bitmap(imageWidth, imageHeight, PixelFormat32bppARGB);
        Graphics* graphics = Graphics::FromImage(outputBitmap);
        
        // 绘制整个图像到输出位图
        graphics->DrawImage(image, 0, 0, imageWidth, imageHeight);
        
        // 保存输出位图为PNG
        CLSID pngClsid;
        int result = GetEncoderClsid(L"image/png", &pngClsid);
        if (result >= 0) {
            if (outputBitmap->Save(wOutputPath.c_str(), &pngClsid, NULL) == Ok) {
                success = true;
                // 输出序号加1
                g_outputSeqNum++;
                writeLog("PNG file processed successfully! Saved as: o" + std::string(6, '0').replace(0, std::to_string(g_outputSeqNum - 1).length(), std::to_string(g_outputSeqNum - 1)) + ".png");
            } else {
                writeLog("Error saving output image: " + actualOutputPath);
            }
        } else {
            writeLog("Error getting PNG encoder CLSID");
        }
        
        // 清理资源
        delete graphics;
        delete outputBitmap;
        delete image;
        
    } catch (...) {
        writeLog("Exception occurred during PNG processing");
    }
    
    // 关闭GDI+
    ShutdownGDIPlus(gdiplusToken);
    return success;
}

std::string find_input_file() {
    std::vector<std::string> possible_files = {"input.png", "input.jpg", "input.jpeg", "input.pdf"};
    
    for (const std::string& file : possible_files) {
        std::ifstream ifile(file);
        if (ifile.good()) {
            ifile.close();
            return file;
        }
    }
    
    return "";
}

// 随机测试相关函数
std::vector<Question> loadQuestions(const std::string& filename) {
    std::vector<Question> questions;
    
    // 使用宽字符流读取文件，确保中文能够正确处理
    FILE* file = _wfopen(StringToWString(filename).c_str(), L"r, ccs=UTF-8");
    if (!file) {
        return questions;
    }
    
    wchar_t line[256];
    while (fgetws(line, sizeof(line), file)) {
        std::wstringstream ss(line);
        Question q;
        std::wstring first, second, third;
        ss >> first >> second >> third;
        
        // 将宽字符串转换为窄字符串，使用系统默认编码
        q.first = WStringToString(first);
        q.second = WStringToString(second);
        q.third = WStringToString(third);
        
        questions.push_back(q);
    }
    
    fclose(file);
    
    return questions;
}

std::string getRandomQuestion(const std::vector<Question>& questions, int mode, Question& selectedQuestion, bool& isFirstColumn) {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    std::uniform_int_distribution<> dist(0, questions.size() - 1);
    int index = dist(gen);
    selectedQuestion = questions[index];
    
    if (mode == 1) {
        isFirstColumn = true;
        return selectedQuestion.first;
    } else if (mode == 2) {
        isFirstColumn = false;
        return selectedQuestion.second;
    } else {
        std::uniform_int_distribution<> colDist(0, 1);
        isFirstColumn = colDist(gen) == 0;
        return isFirstColumn ? selectedQuestion.first : selectedQuestion.second;
    }
}

bool checkAnswer(const Question& question, const std::string& answer, bool isFirstColumn) {
    if (isFirstColumn) {
        return answer == question.second;
    } else {
        return answer == question.first;
    }
}

// OCR输入与手动输入的无缝集成
void integrateOCRAndManualInput() {
    // 首先尝试读取中英文分割模块的输出内容
    std::string segmentationOutput = "segmentation_output.txt";
    std::ifstream segFile(segmentationOutput);
    if (segFile.is_open()) {
        std::stringstream buffer;
        buffer << segFile.rdbuf();
        g_manualInputText = buffer.str();
        segFile.close();
        
        // 读取成功后，将内容直接传入文件系统
        FileSystem fs(g_fileSystemPath);
        fs.addDataAuto(g_manualInputText);
        
        // 记录日志
        writeLog("成功从中英文分割模块读取输出内容并传入文件系统");
        return;
    }
    
    // 自动开启图片分割功能
    if (!g_pngInputPath.empty() && !g_pngOutputPath.empty()) {
        writeLog("开始处理图片分割...");
        
        // 处理当前输入文件
        if (FileExists(g_pngInputPath)) {
            bool processed = ProcessPNG(g_pngInputPath, g_pngOutputPath);
            if (processed) {
                // 生成刚刚处理的输出文件路径
                std::string outputFile = GenerateOutputPath(g_pngOutputPath, g_outputSeqNum - 1);
                writeLog("图片分割完成，开始OCR识别: " + outputFile);
                
                // 将分割后的文件作为OCR输入
                std::vector<unsigned char> file_data = read_file(outputFile);
                if (!file_data.empty()) {
                    std::string base64_data = base64_encode(file_data);
                    std::string file_type = get_file_type(outputFile);
                    if (!file_type.empty()) {
                        json payload;
                        payload["model"] = "glm-ocr";
                        payload["file"] = "data:" + file_type + ";base64," + base64_data;

                        std::string json_payload = payload.dump();
                        std::string response = send_post_request("https://open.bigmodel.cn/api/paas/v4/layout_parsing", json_payload, g_ocrApiKey);
                        if (!response.empty()) {
                            try {
                                json json_response = json::parse(response);
                                if (!json_response.contains("error")) {
                                    if (json_response.contains("md_results")) {
                                        std::string md_results = json_response["md_results"];
                                        write_file(g_ocrOutputPath, md_results);
                                        // 将OCR结果保存到手动输入文本框
                                        g_manualInputText = md_results;
                                        
                                        // 将OCR结果直接传入文件系统
                                        FileSystem fs(g_fileSystemPath);
                                        fs.addDataAuto(g_manualInputText);
                                        
                                        // 识别完成后删除临时图片文件
                                        DeleteFileA(outputFile.c_str());
                                        
                                        // 记录日志
                                        writeLog("OCR识别成功，结果已传入文件系统，临时文件已删除");
                                    }
                                } else {
                                    // 记录错误日志
                                    writeLog("OCR API错误: " + json_response["error"].dump());
                                }
                            } catch (const json::parse_error& e) {
                                // 记录错误日志
                                writeLog("OCR响应解析错误: " + std::string(e.what()));
                            }
                        } else {
                            // 记录错误日志
                            writeLog("OCR API无响应");
                        }
                    } else {
                        // 记录错误日志
                        writeLog("不支持的文件类型");
                    }
                } else {
                    // 记录错误日志
                    writeLog("文件读取失败或文件为空");
                }
            }
            
            // 查找下一个输入文件
            int nextSeq = g_inputSeqNum + 1;
            std::string inputDir = g_pngInputPath;
            size_t lastSlash = inputDir.find_last_of("\\/");
            if (lastSlash != std::string::npos) {
                inputDir = inputDir.substr(0, lastSlash);
            }
            
            std::string nextPath = GenerateInputPath(inputDir, nextSeq);
            if (FileExists(nextPath)) {
                g_inputSeqNum = nextSeq;
                g_pngInputPath = nextPath;
                writeLog("准备处理下一个文件: " + nextPath);
            }
        }
    }
    
    // 如果没有分割模块输出，则尝试OCR输入
    if (g_manualInputText.empty()) {
        std::string input_file = find_input_file();
        if (!input_file.empty()) {
            std::vector<unsigned char> file_data = read_file(input_file);
            if (!file_data.empty()) {
                std::string base64_data = base64_encode(file_data);
                std::string file_type = get_file_type(input_file);
                if (!file_type.empty()) {
                    json payload;
                    payload["model"] = "glm-ocr";
                    payload["file"] = "data:" + file_type + ";base64," + base64_data;

                    std::string json_payload = payload.dump();
                    std::string response = send_post_request("https://open.bigmodel.cn/api/paas/v4/layout_parsing", json_payload, g_ocrApiKey);
                    if (!response.empty()) {
                        try {
                            json json_response = json::parse(response);
                            if (!json_response.contains("error")) {
                                if (json_response.contains("md_results")) {
                                    std::string md_results = json_response["md_results"];
                                    write_file(g_ocrOutputPath, md_results);
                                    // 将OCR结果保存到手动输入文本框
                                    g_manualInputText = md_results;
                                    
                                    // 将OCR结果直接传入文件系统
                                    FileSystem fs(g_fileSystemPath);
                                    fs.addDataAuto(g_manualInputText);
                                    
                                    // 识别完成后删除临时图片文件
                                    DeleteFileA(input_file.c_str());
                                    
                                    // 记录日志
                                    writeLog("OCR识别成功，结果已传入文件系统，临时文件已删除");
                                }
                            } else {
                                // 记录错误日志
                                writeLog("OCR API错误: " + json_response["error"].dump());
                            }
                        } catch (const json::parse_error& e) {
                            // 记录错误日志
                            writeLog("OCR响应解析错误: " + std::string(e.what()));
                        }
                    } else {
                        // 记录错误日志
                        writeLog("OCR API无响应");
                    }
                } else {
                    // 记录错误日志
                    writeLog("不支持的文件类型");
                }
            } else {
                // 记录错误日志
                writeLog("文件读取失败或文件为空");
            }
        }
    }
    // 如果没有OCR输入，则使用手动输入
    if (g_manualInputText.empty()) {
        // 手动输入文本框内容已在GUI中设置
    }
}

// 数据处理模块整合
void processData() {
    // 1. 纠错系统
    setup_console();
    std::vector<std::string> lines = read_file_lines(g_errorInputPath);
    if (!lines.empty()) {
        const int batch_size = 100;
        std::vector<int> all_error_lines;
        clear_error_lines();

        for (int i = 0; i < lines.size(); i += batch_size) {
            int end_line = std::min(i + batch_size - 1, (int)lines.size() - 1);
            std::string request_data = build_ai_request(lines, i, end_line);
            std::string response = send_post_request("https://open.bigmodel.cn/api/paas/v4/chat/completions", request_data, g_apiKey);
            std::vector<int> batch_error_lines = parse_ai_response(response, i, end_line);
            all_error_lines.insert(all_error_lines.end(), batch_error_lines.begin(), batch_error_lines.end());
            write_error_lines(batch_error_lines);
            Sleep(1000);
        }

        std::string report = "# 纠错系统报告\n\n";
        report += "## 输入文件: " + g_errorInputPath + "\n";
        report += "## 检查结果\n\n";

        std::sort(all_error_lines.begin(), all_error_lines.end());

        for (int i = 0; i < lines.size(); i++) {
            int line_num = i + 1;
            bool is_error = std::find(all_error_lines.begin(), all_error_lines.end(), line_num) != all_error_lines.end();
            report += "**行 " + std::to_string(line_num) + "**: " + (is_error ? "不正确" : "正确") + "\n";
            if (is_error) {
                g_errorLines.push_back("行 " + std::to_string(line_num) + ": " + lines[i]);
            }
        }

        write_file(g_errorOutputPath, report);
    }

    // 2. 排序与频率统计
    std::ifstream inFile(g_fileSystemPath);
    if (inFile) {
        std::map<std::string, ContentInfo> contentMap;
        std::string line;
        int lineNum = 0;

        while (std::getline(inFile, line)) {
            lineNum++;
            if (line.empty()) continue;

            std::string contentPart;
            parseLine(line, contentPart);

            if (!contentPart.empty()) {
                contentMap[contentPart].count++;
                contentMap[contentPart].lineNumbers.push_back(lineNum);
            }
        }
        inFile.close();

        // 保存频率统计结果
        g_frequencyMap.clear();
        for (const auto& entry : contentMap) {
            g_frequencyMap[entry.first] = entry.second.count;
        }

        // 排序
        g_sortedFrequency.clear();
        for (const auto& entry : g_frequencyMap) {
            g_sortedFrequency.push_back(std::make_pair(entry.first, entry.second));
        }
        std::sort(g_sortedFrequency.begin(), g_sortedFrequency.end(), [](const std::pair<std::string, int>& a, const std::pair<std::string, int>& b) {
            return a.second > b.second;
        });

        // 输出结果
        create_directory("temp");
        outputResults(contentMap, "temp/statistic.md");
        outputSortedResults(contentMap, "temp/sort.md");
    }

    // 3. 无对照识别
    std::ifstream singleFile(g_fileSystemPath);
    if (singleFile) {
        g_singleLines.clear();
        g_singleContents.clear();
        std::string line;
        int line_number = 0;
        
        while (std::getline(singleFile, line)) {
            line_number++;
            
            // 检查是否包含中文
            bool chinese = hasChinese(line);
            // 检查是否包含英文
            bool english = hasEnglish(line);
            
            // 如果只包含中文或只包含英文，则记录行号
            if ((chinese && !english) || (!chinese && english)) {
                g_singleLines.push_back(line_number);
                g_singleContents.push_back(line);
            }
        }
        
        singleFile.close();
    }
}

// 排序结果显示窗口过程
LRESULT CALLBACK SortResultWindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_CREATE: {
        // 创建排序结果显示区域
        CreateWindowExW(0, L"STATIC", L"排序结果（按频率降序）", WS_VISIBLE | WS_CHILD, 10, 10, 780, 20, hwnd, NULL, NULL, NULL);
        CreateWindowExW(0, L"EDIT", L"", WS_VISIBLE | WS_CHILD | WS_VSCROLL | ES_MULTILINE | ES_READONLY, 10, 40, 780, 450, hwnd, (HMENU)100, NULL, NULL);
        
        // 填充排序结果
        std::wstring resultText;
        for (const auto& entry : g_sortedFrequency) {
            resultText += StringToWString(entry.first) + L" | 出现次数: " + StringToWString(std::to_string(entry.second)) + L"\r\n";
        }
        SetWindowTextW(GetDlgItem(hwnd, 100), resultText.c_str());
        
        break;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        break;
    default:
        return DefWindowProc(hwnd, uMsg, wParam, lParam);
    }
    return 0;
}

// 无对照识别结果显示窗口过程
LRESULT CALLBACK SingleDetectorWindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_CREATE: {
        // 创建无对照识别结果显示区域
        CreateWindowExW(0, L"STATIC", L"无对照识别结果", WS_VISIBLE | WS_CHILD, 10, 10, 780, 20, hwnd, NULL, NULL, NULL);
        CreateWindowExW(0, L"EDIT", L"", WS_VISIBLE | WS_CHILD | WS_VSCROLL | ES_MULTILINE | ES_READONLY, 10, 40, 780, 450, hwnd, (HMENU)200, NULL, NULL);
        
        // 填充无对照识别结果
        std::wstring resultText;
        for (size_t i = 0; i < g_singleLines.size(); i++) {
            resultText += L"行号: " + StringToWString(std::to_string(g_singleLines[i])) + L"\r\n";
            resultText += L"内容: " + StringToWString(g_singleContents[i]) + L"\r\n\r\n";
        }
        SetWindowTextW(GetDlgItem(hwnd, 200), resultText.c_str());
        
        break;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        break;
    default:
        return DefWindowProc(hwnd, uMsg, wParam, lParam);
    }
    return 0;
}

// 随机测试窗口过程
LRESULT CALLBACK RandomTestWindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    static HWND hMode1, hMode2, hMode3, hQuestion, hAnswer, hSubmit, hResult, hScore, hNext;
    static std::vector<Question> g_testQuestions;
    static int g_testScore = 0;
    static int g_testMode = 1;
    static std::string g_testCurrentQuestion;
    static std::string g_testCorrectAnswer;
    static bool g_testIsFirstColumn;
    static bool g_testQuestionSubmitted = false;
    
    switch (uMsg) {
    case WM_CREATE: {
        // 加载问题
        g_testQuestions = loadQuestions("questions.md");
        
        if (g_testQuestions.empty()) {
            MessageBoxW(hwnd, L"没有加载到问题！", L"错误", MB_OK);
        }
        
        // 创建模式选择按钮，使用宽字符
        CreateWindowExW(0, L"STATIC", L"选择模式:", WS_VISIBLE | WS_CHILD, 20, 20, 100, 20, hwnd, NULL, NULL, NULL);
        hMode1 = CreateWindowExW(0, L"BUTTON", L"只提问第一列", WS_VISIBLE | WS_CHILD | BS_RADIOBUTTON, 120, 20, 120, 20, hwnd, (HMENU)1, NULL, NULL);
        hMode2 = CreateWindowExW(0, L"BUTTON", L"只提问第二列", WS_VISIBLE | WS_CHILD | BS_RADIOBUTTON, 260, 20, 120, 20, hwnd, (HMENU)2, NULL, NULL);
        hMode3 = CreateWindowExW(0, L"BUTTON", L"两列都提问", WS_VISIBLE | WS_CHILD | BS_RADIOBUTTON, 400, 20, 120, 20, hwnd, (HMENU)3, NULL, NULL);
        
        // 默认选择模式1
        CheckRadioButton(hwnd, 1, 3, 1);
        
        // 创建问题显示区域，使用宽字符
        CreateWindowExW(0, L"STATIC", L"问题:", WS_VISIBLE | WS_CHILD, 20, 60, 60, 20, hwnd, NULL, NULL, NULL);
        hQuestion = CreateWindowExW(0, L"STATIC", L"", WS_VISIBLE | WS_CHILD | WS_BORDER, 80, 60, 400, 40, hwnd, NULL, NULL, NULL);
        
        // 创建答案输入框，使用宽字符
        CreateWindowExW(0, L"STATIC", L"答案:", WS_VISIBLE | WS_CHILD, 20, 120, 60, 20, hwnd, NULL, NULL, NULL);
        hAnswer = CreateWindowExW(0, L"EDIT", L"", WS_VISIBLE | WS_CHILD | WS_BORDER, 80, 120, 400, 25, hwnd, NULL, NULL, NULL);
        
        // 创建提交按钮，使用宽字符
        hSubmit = CreateWindowExW(0, L"BUTTON", L"提交", WS_VISIBLE | WS_CHILD, 200, 160, 80, 30, hwnd, (HMENU)4, NULL, NULL);
        
        // 创建结果显示区域，使用宽字符
        CreateWindowExW(0, L"STATIC", L"结果:", WS_VISIBLE | WS_CHILD, 20, 210, 60, 20, hwnd, NULL, NULL, NULL);
        hResult = CreateWindowExW(0, L"STATIC", L"", WS_VISIBLE | WS_CHILD | WS_BORDER, 80, 210, 400, 40, hwnd, NULL, NULL, NULL);
        
        // 创建分数显示区域，使用宽字符
        CreateWindowExW(0, L"STATIC", L"分数:", WS_VISIBLE | WS_CHILD, 20, 270, 60, 20, hwnd, NULL, NULL, NULL);
        hScore = CreateWindowExW(0, L"STATIC", L"0", WS_VISIBLE | WS_CHILD | WS_BORDER, 80, 270, 100, 25, hwnd, NULL, NULL, NULL);
        
        // 创建下一题按钮，使用宽字符
        hNext = CreateWindowExW(0, L"BUTTON", L"下一题", WS_VISIBLE | WS_CHILD, 200, 310, 100, 30, hwnd, (HMENU)5, NULL, NULL);
        
        // 生成第一个问题
        if (!g_testQuestions.empty()) {
            Question selectedQuestion;
            g_testCurrentQuestion = getRandomQuestion(g_testQuestions, g_testMode, selectedQuestion, g_testIsFirstColumn);
            g_testCorrectAnswer = g_testIsFirstColumn ? selectedQuestion.second : selectedQuestion.first;
            // 使用宽字符设置问题文本
            SetWindowTextW(hQuestion, StringToWString(g_testCurrentQuestion).c_str());
        }
        break;
    }
    
    case WM_COMMAND: {
        int wmId = LOWORD(wParam);
        HWND hWnd = (HWND)lParam;
        
        // 处理单选按钮点击事件
        if (hWnd == hMode1) {
            CheckRadioButton(hwnd, 1, 3, 1);
            g_testMode = 1;
        } else if (hWnd == hMode2) {
            CheckRadioButton(hwnd, 1, 3, 2);
            g_testMode = 2;
        } else if (hWnd == hMode3) {
            CheckRadioButton(hwnd, 1, 3, 3);
            g_testMode = 3;
        }
        
        switch (wmId) {
        case 4: // 提交按钮
            {
                // 检查问题是否已经提交过
                if (g_testQuestionSubmitted) {
                    return 0;
                }
                
                // 获取用户输入的答案，使用宽字符
                wchar_t answerBuffer[256];
                GetWindowTextW(hAnswer, answerBuffer, sizeof(answerBuffer) / sizeof(wchar_t));
                std::wstring wideUserAnswer = answerBuffer;
                std::string userAnswer = WStringToString(wideUserAnswer);
                
                // 验证答案
                bool isCorrect = userAnswer == g_testCorrectAnswer;
                
                // 更新分数和结果
                if (isCorrect) {
                    g_testScore++;
                    SetWindowTextW(hResult, L"正确！");
                } else {
                    std::wstring wideResult = L"错误！正确答案: " + StringToWString(g_testCorrectAnswer);
                    SetWindowTextW(hResult, wideResult.c_str());
                }
                
                // 更新分数显示
                wchar_t scoreBuffer[32];
                swprintf(scoreBuffer, sizeof(scoreBuffer) / sizeof(wchar_t), L"%d", g_testScore);
                SetWindowTextW(hScore, scoreBuffer);
                
                // 标记问题已提交
                g_testQuestionSubmitted = true;
            }
            break;
        case 5: // 下一题按钮
            // 清空答案和结果，使用宽字符
            SetWindowTextW(hAnswer, L"");
            SetWindowTextW(hResult, L"");
            
            // 生成新问题
            if (!g_testQuestions.empty()) {
                Question selectedQuestion;
                g_testCurrentQuestion = getRandomQuestion(g_testQuestions, g_testMode, selectedQuestion, g_testIsFirstColumn);
                g_testCorrectAnswer = g_testIsFirstColumn ? selectedQuestion.second : selectedQuestion.first;
                // 使用宽字符设置问题文本
                SetWindowTextW(hQuestion, StringToWString(g_testCurrentQuestion).c_str());
            }
            // 标记问题未提交
            g_testQuestionSubmitted = false;
            break;
        }
        break;
    }
    
    case WM_DESTROY:
        PostQuitMessage(0);
        break;
    
    default:
        return DefWindowProc(hwnd, uMsg, wParam, lParam);
    }
    
    return 0;
}

// 主窗口过程
LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_CREATE: {
        // 创建模块选择按钮
        CreateWindowExW(0, L"BUTTON", L"文件系统", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            10, 10, 100, 30, hwnd, (HMENU)1, NULL, NULL);
        CreateWindowExW(0, L"BUTTON", L"OCR输入", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            120, 10, 100, 30, hwnd, (HMENU)2, NULL, NULL);
        CreateWindowExW(0, L"BUTTON", L"手动输入", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            230, 10, 100, 30, hwnd, (HMENU)3, NULL, NULL);
        CreateWindowExW(0, L"BUTTON", L"数据处理", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            340, 10, 100, 30, hwnd, (HMENU)4, NULL, NULL);
        CreateWindowExW(0, L"BUTTON", L"随机测试", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            450, 10, 100, 30, hwnd, (HMENU)5, NULL, NULL);
        
        // 创建操作按钮
        CreateWindowExW(0, L"BUTTON", L"执行", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            560, 10, 80, 30, hwnd, (HMENU)10, NULL, NULL);
        CreateWindowExW(0, L"BUTTON", L"配置", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            650, 10, 80, 30, hwnd, (HMENU)11, NULL, NULL);
        CreateWindowExW(0, L"BUTTON", L"查看日志", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            740, 10, 100, 30, hwnd, (HMENU)12, NULL, NULL);
        
        // 创建状态文本框
        CreateWindowExW(0, L"STATIC", L"当前模块: 文件系统", WS_VISIBLE | WS_CHILD,
            10, 50, 850, 20, hwnd, (HMENU)20, NULL, NULL);
        CreateWindowExW(0, L"STATIC", L"状态: 就绪", WS_VISIBLE | WS_CHILD,
            10, 70, 850, 20, hwnd, (HMENU)21, NULL, NULL);
        
        // 创建详细信息文本框
        CreateWindowExW(0, L"EDIT", L"", WS_VISIBLE | WS_CHILD | WS_VSCROLL | ES_MULTILINE | ES_READONLY,
            10, 100, 850, 300, hwnd, (HMENU)30, NULL, NULL);
        
        // 创建手动输入文本框
        CreateWindowExW(0, L"STATIC", L"手动输入:", WS_VISIBLE | WS_CHILD,
            10, 410, 80, 20, hwnd, (HMENU)40, NULL, NULL);
        CreateWindowExW(0, L"EDIT", L"", WS_VISIBLE | WS_CHILD | WS_VSCROLL | ES_MULTILINE,
            100, 410, 760, 100, hwnd, (HMENU)41, NULL, NULL);
        
        // 创建数据处理结果按钮
        CreateWindowExW(0, L"BUTTON", L"查看排序结果", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            10, 520, 120, 30, hwnd, (HMENU)50, NULL, NULL);
        CreateWindowExW(0, L"BUTTON", L"查看无对照识别结果", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            140, 520, 160, 30, hwnd, (HMENU)51, NULL, NULL);
        
        break;
    }
    
    case WM_COMMAND: {
        int wmId = LOWORD(wParam);
        
        switch (wmId) {
        case 1: // 文件系统
            g_currentModule = "file_system";
            SetWindowTextW(GetDlgItem(hwnd, 20), L"当前模块: 文件系统");
            SetWindowTextW(GetDlgItem(hwnd, 21), L"状态: 就绪");
            SetWindowTextW(GetDlgItem(hwnd, 30), L"功能: 管理中英文数据的存储和检索\n操作: 点击执行按钮添加测试数据");
            break;
            
        case 2: // OCR输入
            g_currentModule = "ocr_input";
            SetWindowTextW(GetDlgItem(hwnd, 20), L"当前模块: OCR输入");
            SetWindowTextW(GetDlgItem(hwnd, 21), L"状态: 就绪");
            SetWindowTextW(GetDlgItem(hwnd, 30), L"功能: 从图片或PDF中提取文字\n操作: 点击执行按钮进行OCR识别\n\n使用方法:\n1. 确保paths.txt文件中配置了正确的输入输出路径\n2. 输入文件夹中的图片需按6位编号命名（如000000.png）\n3. 点击执行按钮后，系统会自动进行图片分割\n4. 分割后的文件会自动进行OCR识别\n5. 识别结果会自动输出到文件系统\n6. 临时文件会在识别完成后自动删除");
            break;
            
        case 3: // 手动输入
            g_currentModule = "manual_input";
            SetWindowTextW(GetDlgItem(hwnd, 20), L"当前模块: 手动输入");
            SetWindowTextW(GetDlgItem(hwnd, 21), L"状态: 就绪");
            SetWindowTextW(GetDlgItem(hwnd, 30), L"功能: 通过文本框手动输入数据\n操作: 在下方文本框中输入数据，点击执行按钮保存");
            break;
            
        case 4: // 数据处理
            g_currentModule = "data_processing";
            SetWindowTextW(GetDlgItem(hwnd, 20), L"当前模块: 数据处理");
            SetWindowTextW(GetDlgItem(hwnd, 21), L"状态: 就绪");
            SetWindowTextW(GetDlgItem(hwnd, 30), L"功能: 纠错系统、排序与频率统计、无对照识别\n操作: 点击执行按钮进行一键数据处理");
            break;
            
        case 5: // 随机测试
            g_currentModule = "random_test";
            SetWindowTextW(GetDlgItem(hwnd, 20), L"当前模块: 随机测试");
            SetWindowTextW(GetDlgItem(hwnd, 21), L"状态: 就绪");
            SetWindowTextW(GetDlgItem(hwnd, 30), L"功能: 基于文件系统数据的随机测试\n操作: 点击执行按钮打开随机测试界面");
            break;
            
        case 10: // 执行
            SetWindowTextW(GetDlgItem(hwnd, 21), L"状态: 执行中...");
            
            if (g_currentModule == "file_system") {
                // 文件系统测试
                FileSystem fs(g_fileSystemPath);
                bool success1 = fs.addDataAuto("这是一段中文内容");
                bool success2 = fs.addDataAuto("This is an English content");
                if (success1 && success2) {
                    SetWindowTextW(GetDlgItem(hwnd, 21), L"状态: 执行完成，数据添加成功");
                    SetWindowTextW(GetDlgItem(hwnd, 30), L"数据添加成功！\n添加了：\n1. 这是一段中文内容\n2. This is an English content");
                } else {
                    SetWindowTextW(GetDlgItem(hwnd, 21), L"状态: 执行失败，数据添加失败");
                    SetWindowTextW(GetDlgItem(hwnd, 30), L"数据添加失败，请检查文件权限或磁盘空间。");
                }
            } else if (g_currentModule == "ocr_input") {
                // OCR输入测试
                integrateOCRAndManualInput();
                if (!g_manualInputText.empty()) {
                    SetWindowTextW(GetDlgItem(hwnd, 21), L"状态: 执行完成，OCR识别成功");
                    SetWindowTextW(GetDlgItem(hwnd, 30), StringToWString("OCR识别结果：\n" + g_manualInputText).c_str());
                } else {
                    SetWindowTextW(GetDlgItem(hwnd, 21), L"状态: 执行失败，OCR识别失败");
                    SetWindowTextW(GetDlgItem(hwnd, 30), L"OCR识别失败，请检查输入文件是否存在或格式是否正确。");
                }
            } else if (g_currentModule == "manual_input") {
                // 手动输入测试
                wchar_t inputBuffer[4096];
                GetWindowTextW(GetDlgItem(hwnd, 41), inputBuffer, sizeof(inputBuffer) / sizeof(wchar_t));
                std::wstring wideInput = inputBuffer;
                g_manualInputText = WStringToString(wideInput);
                if (!g_manualInputText.empty()) {
                    // 保存手动输入数据到文件系统
                    FileSystem fs(g_fileSystemPath);
                    bool success = fs.addDataAuto(g_manualInputText);
                    if (success) {
                        SetWindowTextW(GetDlgItem(hwnd, 21), L"状态: 执行完成，手动输入保存成功");
                        SetWindowTextW(GetDlgItem(hwnd, 30), StringToWString("手动输入保存成功！\n输入内容：\n" + g_manualInputText).c_str());
                    } else {
                        SetWindowTextW(GetDlgItem(hwnd, 21), L"状态: 执行失败，手动输入保存失败");
                        SetWindowTextW(GetDlgItem(hwnd, 30), L"手动输入保存失败，请检查文件权限或磁盘空间。");
                    }
                } else {
                    SetWindowTextW(GetDlgItem(hwnd, 21), L"状态: 执行失败，手动输入为空");
                    SetWindowTextW(GetDlgItem(hwnd, 30), L"请在手动输入文本框中输入内容。");
                }
            } else if (g_currentModule == "data_processing") {
                // 数据处理测试
                processData();
                SetWindowTextW(GetDlgItem(hwnd, 21), L"状态: 执行完成，数据处理成功");
                
                // 显示纠错系统结果
                std::wstring errorText = L"纠错系统结果：\n";
                if (g_errorLines.empty()) {
                    errorText += L"未发现错误内容\n\n";
                } else {
                    for (const auto& line : g_errorLines) {
                        errorText += StringToWString(line) + L"\r\n";
                    }
                    errorText += L"\n";
                }
                
                // 显示排序与频率统计结果
                errorText += L"排序与频率统计结果：\n";
                errorText += L"已生成统计结果文件：temp/statistic.md 和 temp/sort.md\n\n";
                
                // 显示无对照识别结果
                errorText += L"无对照识别结果：\n";
                errorText += L"发现 " + StringToWString(std::to_string(g_singleLines.size())) + L" 个无对照数据\n";
                
                SetWindowTextW(GetDlgItem(hwnd, 30), errorText.c_str());
            } else if (g_currentModule == "random_test") {
                // 随机测试
                // 注册随机测试窗口类
                WNDCLASSEXW wc = { 0 };
                wc.cbSize = sizeof(WNDCLASSEXW);
                wc.style = CS_HREDRAW | CS_VREDRAW;
                wc.lpfnWndProc = RandomTestWindowProc;
                wc.hInstance = GetModuleHandle(NULL);
                wc.hCursor = LoadCursor(NULL, IDC_ARROW);
                wc.hbrBackground = (HBRUSH)(COLOR_WINDOW+1);
                wc.lpszClassName = L"RandomTestWindow";
                
                RegisterClassExW(&wc);
                
                // 创建随机测试窗口
                HWND testWnd = CreateWindowExW(
                    0,
                    L"RandomTestWindow",
                    L"随机测试系统",
                    WS_OVERLAPPEDWINDOW,
                    CW_USEDEFAULT, CW_USEDEFAULT, 600, 400,
                    NULL,
                    NULL,
                    GetModuleHandle(NULL),
                    NULL
                );
                
                if (testWnd) {
                    ShowWindow(testWnd, SW_SHOW);
                    UpdateWindow(testWnd);
                    SetWindowTextW(GetDlgItem(hwnd, 21), L"状态: 执行完成，随机测试窗口已打开");
                    SetWindowTextW(GetDlgItem(hwnd, 30), L"随机测试窗口已打开，请在新窗口中进行测试。");
                } else {
                    SetWindowTextW(GetDlgItem(hwnd, 21), L"状态: 执行失败，随机测试窗口创建失败");
                    SetWindowTextW(GetDlgItem(hwnd, 30), L"随机测试窗口创建失败，请检查系统资源。");
                }
            }
            break;
            
        case 11: // 配置
            // 这里可以添加配置界面，暂时简化处理
            MessageBoxW(hwnd, L"配置功能开发中", L"提示", MB_OK);
            break;
            
        case 12: { // 查看日志
            // 创建日志查看窗口
            WNDCLASSEXW logWc = { 0 };
            logWc.cbSize = sizeof(WNDCLASSEXW);
            logWc.style = CS_HREDRAW | CS_VREDRAW;
            logWc.lpfnWndProc = [](HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) -> LRESULT {
                switch (uMsg) {
                case WM_CREATE: {
                    CreateWindowExW(0, L"STATIC", L"系统日志", WS_VISIBLE | WS_CHILD, 10, 10, 780, 20, hwnd, NULL, NULL, NULL);
                    CreateWindowExW(0, L"EDIT", L"", WS_VISIBLE | WS_CHILD | WS_VSCROLL | ES_MULTILINE | ES_READONLY, 10, 40, 780, 450, hwnd, (HMENU)100, NULL, NULL);
                    
                    // 填充日志内容
                    std::string logFile = "system.log";
                    std::ifstream log(logFile);
                    std::string logContent;
                    if (log.is_open()) {
                        std::stringstream buffer;
                        buffer << log.rdbuf();
                        logContent = buffer.str();
                        log.close();
                    } else {
                        logContent = "日志文件不存在或无法打开";
                    }
                    
                    SetWindowTextW(GetDlgItem(hwnd, 100), StringToWString(logContent).c_str());
                    break;
                }
                case WM_DESTROY:
                    PostQuitMessage(0);
                    break;
                default:
                    return DefWindowProc(hwnd, uMsg, wParam, lParam);
                }
                return 0;
            };
            logWc.hInstance = GetModuleHandle(NULL);
            logWc.hCursor = LoadCursor(NULL, IDC_ARROW);
            logWc.hbrBackground = (HBRUSH)(COLOR_WINDOW+1);
            logWc.lpszClassName = L"LogWindow";
            
            RegisterClassExW(&logWc);
            
            HWND logWnd = CreateWindowExW(
                0,
                L"LogWindow",
                L"系统日志",
                WS_OVERLAPPEDWINDOW,
                CW_USEDEFAULT, CW_USEDEFAULT, 800, 500,
                NULL,
                NULL,
                GetModuleHandle(NULL),
                NULL
            );
            
            if (logWnd) {
                ShowWindow(logWnd, SW_SHOW);
                UpdateWindow(logWnd);
            }
            break;
        }
            
        case 50: { // 查看排序结果
            // 注册排序结果窗口类
            WNDCLASSEXW sortWc = { 0 };
            sortWc.cbSize = sizeof(WNDCLASSEXW);
            sortWc.style = CS_HREDRAW | CS_VREDRAW;
            sortWc.lpfnWndProc = SortResultWindowProc;
            sortWc.hInstance = GetModuleHandle(NULL);
            sortWc.hCursor = LoadCursor(NULL, IDC_ARROW);
            sortWc.hbrBackground = (HBRUSH)(COLOR_WINDOW+1);
            sortWc.lpszClassName = L"SortResultWindow";
            
            RegisterClassExW(&sortWc);
            
            // 创建排序结果窗口
            HWND sortWnd = CreateWindowExW(
                0,
                L"SortResultWindow",
                L"排序结果",
                WS_OVERLAPPEDWINDOW,
                CW_USEDEFAULT, CW_USEDEFAULT, 800, 500,
                NULL,
                NULL,
                GetModuleHandle(NULL),
                NULL
            );
            
            if (sortWnd) {
                ShowWindow(sortWnd, SW_SHOW);
                UpdateWindow(sortWnd);
            }
            break;
        }
        case 51: { // 查看无对照识别结果
            // 注册无对照识别结果窗口类
            WNDCLASSEXW singleWc = { 0 };
            singleWc.cbSize = sizeof(WNDCLASSEXW);
            singleWc.style = CS_HREDRAW | CS_VREDRAW;
            singleWc.lpfnWndProc = SingleDetectorWindowProc;
            singleWc.hInstance = GetModuleHandle(NULL);
            singleWc.hCursor = LoadCursor(NULL, IDC_ARROW);
            singleWc.hbrBackground = (HBRUSH)(COLOR_WINDOW+1);
            singleWc.lpszClassName = L"SingleDetectorWindow";
            
            RegisterClassExW(&singleWc);
            
            // 创建无对照识别结果窗口
            HWND singleWnd = CreateWindowExW(
                0,
                L"SingleDetectorWindow",
                L"无对照识别结果",
                WS_OVERLAPPEDWINDOW,
                CW_USEDEFAULT, CW_USEDEFAULT, 800, 500,
                NULL,
                NULL,
                GetModuleHandle(NULL),
                NULL
            );
            
            if (singleWnd) {
                ShowWindow(singleWnd, SW_SHOW);
                UpdateWindow(singleWnd);
            }
            break;
        }
        }
        break;
    }
    
    case WM_DESTROY:
        PostQuitMessage(0);
        break;
    
    default:
        return DefWindowProc(hwnd, uMsg, wParam, lParam);
    }
    return 0;
}

// 主函数
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    // 初始化GDI+
    ULONG_PTR gdiplusToken = InitializeGDIPlus();
    
    // 读取路径配置文件
    ReadPathsFromFile();
    
    // 注册窗口类
    WNDCLASSEXW wc = { 0 };
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW+1);
    wc.lpszClassName = CLASS_NAME;
    
    RegisterClassExW(&wc);
    
    // 创建主窗口
    HWND hwnd = CreateWindowExW(
        0,
        CLASS_NAME,
        L"多功能文本处理系统",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 900, 600,
        NULL,
        NULL,
        hInstance,
        NULL
    );
    
    if (hwnd == NULL) {
        ShutdownGDIPlus(gdiplusToken);
        return 0;
    }
    
    // 显示窗口
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);
    
    // 消息循环
    MSG msg = { 0 };
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    
    // 关闭GDI+
    ShutdownGDIPlus(gdiplusToken);
    
    return (int)msg.wParam;
}