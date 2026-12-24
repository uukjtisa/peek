// A profile's face: a coloured circle with a letter, a symbol or a picture. Also Peek's icon with that face on its corner.
#pragma once
#include "ui/canvas.h"

struct Face { int color = 0; std::wstring letter; wchar_t symbol = 0; std::wstring file; };   // the first of file, symbol and letter that is set
Picture facePicture(const Face& f, UINT px);
Picture pictureOf(HBITMAP b);
Picture appPicture(UINT px);                                                  // Peek's own icon
Picture agentCursor(const std::wstring& name, float scale, float ring, float tilt = 0);        // an arrow with its name; ring: 0 to 1 while it clicks, else -1
std::string facePng(const Face& f, UINT px);
std::string pngOf(const Picture& p); Picture fitPicture(const Picture& p, UINT most); Picture cutPicture(const Picture& p, RECT box);   // no side longer than `most`; a part of it
bool keepFace(const std::vector<BYTE>& image, const std::wstring& file);      // any picture, cut to a circle and saved as a PNG
bool badgeIcon(const Face& f, const std::wstring& file);                      // writes an .ico with every size Windows asks for
