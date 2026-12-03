#include "render/Text.h"
#include <unordered_map>

static constexpr size_t MAX_TEXT_ENTRIES = 300; // 초 단위 숫자처럼 계속 바뀌는 문자열이 쌓이지 않게 한다.
static std::unordered_map<std::string, TextTexture> textTextures; // 키: "크기:문자열".

// 문자열을 GDI로 그려 텍스처 하나로 만든다.
static TextTexture Rasterize(const std::string &utf8, int pixelHeight)
{
    TextTexture result;
    int wideLength = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), nullptr, 0);
    if (wideLength <= 0) { return result; }
    std::wstring wide(static_cast<size_t>(wideLength), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), wide.data(), wideLength);

    HDC dc = CreateCompatibleDC(nullptr);
    if (!dc) { return result; }
    HFONT font = CreateFontW(-pixelHeight, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                             CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Malgun Gothic");
    HGDIOBJ oldFont = SelectObject(dc, font);
    SIZE size{};
    GetTextExtentPoint32W(dc, wide.c_str(), wideLength, &size);
    int width = std::max(static_cast<int>(size.cx) + 2, 1);
    int height = std::max(static_cast<int>(size.cy), 1);

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height; // 음수 = 위에서 아래로(첫 행이 글자 윗부분).
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void *bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (bitmap && bits)
    {
        HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
        std::fill_n(static_cast<unsigned char *>(bits), static_cast<size_t>(width) * height * 4, static_cast<unsigned char>(0));
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        TextOutW(dc, 1, 0, wide.c_str(), wideLength);
        GdiFlush();

        // 검은 바탕에 흰 글자를 그렸으므로 밝기(초록 채널)가 곧 글자의 불투명도다.
        // 흰색(RGB = 255) + 알파로 올려 셰이더의 texel.a * alpha 식 하나로 그린다(색은 objectColor로 준다).
        const unsigned char *bgra = static_cast<const unsigned char *>(bits);
        std::vector<unsigned char> rgba(static_cast<size_t>(width) * height * 4);
        for (size_t i = 0; i < rgba.size(); i += 4)
        {
            rgba[i] = rgba[i + 1] = rgba[i + 2] = 255;
            rgba[i + 3] = bgra[i + 1];
        }

        glGenTextures(1, &result.texture);
        glBindTexture(GL_TEXTURE_2D, result.texture);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        // GDI 비트맵은 첫 행이 글자 윗부분이고, UI 사각형도 v = 0이 화면 위쪽이므로 뒤집지 않고 올린다.
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        result.width = width;
        result.height = height;
        SelectObject(dc, oldBitmap);
    }
    if (bitmap) { DeleteObject(bitmap); }
    SelectObject(dc, oldFont);
    DeleteObject(font);
    DeleteDC(dc);
    return result;
}

const TextTexture &GetTextTexture(const std::string &utf8, int pixelHeight)
{
    std::string key = std::to_string(pixelHeight) + ":" + utf8;
    auto found = textTextures.find(key);
    if (found != textTextures.end())
    {
        return found->second;
    }
    if (textTextures.size() >= MAX_TEXT_ENTRIES)
    {
        DeleteTextTextures();
    }
    return textTextures.emplace(key, Rasterize(utf8, std::max(pixelHeight, 4))).first->second;
}

void DeleteTextTextures()
{
    for (auto &entry : textTextures)
    {
        if (entry.second.texture)
        {
            glDeleteTextures(1, &entry.second.texture);
        }
    }
    textTextures.clear();
}
