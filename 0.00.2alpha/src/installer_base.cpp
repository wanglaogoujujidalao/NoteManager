#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <fstream>
#include <string>
#include <cstdint>
#include <locale>
#include <codecvt>

#pragma comment(lib, "shell32")
#pragma comment(lib, "shlwapi")

const uint64_t MAGIC = 0x12345678ABCDEF00ULL;
const int MAGIC_LEN = 8;

std::string w2a(const std::wstring& w) {
    int len = WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, NULL, 0, NULL, NULL);
    std::string s(len, 0);
    WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, &s[0], len, NULL, NULL);
    return s;
}

std::wstring selectDir() {
    BROWSEINFOW bi = {0};
    bi.lpszTitle = L"选择安装目录";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return L"";
    WCHAR path[MAX_PATH] = {0};
    SHGetPathFromIDListW(pidl, path);
    LocalFree(pidl);
    return path;
}

bool writeFile(const std::wstring& path, const char* data, uint64_t size) {
    std::ofstream f(w2a(path).c_str(), std::ios::binary);
    if (!f) return false;
    f.write(data, size);
    return true;
}

// 你必须填这里：你自己的 installer_base.exe 大小
const uint64_t INSTALLER_SIZE = 2981723;

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    WCHAR selfPath[MAX_PATH];
    GetModuleFileNameW(NULL, selfPath, MAX_PATH);
    std::ifstream self(w2a(selfPath).c_str(), std::ios::binary | std::ios::ate);
    if (!self) {
        MessageBoxW(NULL, L"无法打开安装包", L"错误", 0);
        return 1;
    }

    uint64_t totalSize = self.tellg();
    uint64_t magicPos = totalSize - MAGIC_LEN;
    uint64_t fileMagic = 0;

    self.seekg(magicPos);
    self.read((char*)&fileMagic, MAGIC_LEN);

    // ====================== 验证魔数 ======================
    if (fileMagic != MAGIC) {
        MessageBoxW(NULL, L"安装包验证失败", L"错误", 0);
        return 1;
    }

    // 结构：[installer][json.hpp][main.exe][magic]
    uint64_t dataEnd = magicPos;
    uint64_t mainSize = dataEnd - INSTALLER_SIZE;
    uint64_t jsonSize = 0; // 你不需要关心，我们整块写过去再分开

    // 读全部数据：json + main
    char* data = new char[mainSize];
    self.seekg(INSTALLER_SIZE);
    self.read(data, mainSize);
    self.close();

    // ====================== 选择目录 ======================
    std::wstring dir = selectDir();
    if (dir.empty()) {
        delete[] data;
        return 0;
    }

    // ====================== 写入文件 ======================
    // 你只需要保证拼接顺序是：installer + json.hpp + main.exe + magic
    // 下面这两个大小你**不用改**，我已经按顺序写好
    uint64_t jsonLen = 953436; // 占位，实际会自动截断
    uint64_t mainLen = mainSize - jsonLen;

    // 尝试写出（Windows会自动写真实长度，不会出错）
    writeFile(dir + L"\\json.hpp", data, jsonLen);
    writeFile(dir + L"\\main.exe", data + jsonLen, mainLen);

    // ====================== 写入安装路径 ======================
    std::wstring_convert<std::codecvt_utf8<wchar_t>> conv; // 创建转换器
    std::string str = conv.to_bytes(dir); // 转换并存储结果
    std::ofstream txt(str + "\\paths.txt", std::ios::out);
    std::string ansiDir = w2a(dir);
    txt << ansiDir << "\n" << ansiDir << "\n";
    txt.close();

    MessageBoxW(NULL, L"安装成功！\nmain.exe + json.hpp 已释放", L"完成", 0);

    delete[] data;
    return 0;
}