// Title, artist, album and cover of a song, read and written inside the file: MP3 (ID3v2.3 and 2.4), M4A/MP4, FLAC, Ogg and Opus. The sound itself is never
// touched, and everything else the file says about itself stays. No Windows here, so it can be tested.
#pragma once
#include <string>

struct SongTags { std::string title, artist, album, cover; bool noCover = false; };        // UTF-8. cover: the picture's bytes, JPEG or PNG
bool readTags(const std::string& file, SongTags& out);               // false: a kind of file it doesn't know
// `file` becomes the new file. An empty title, artist or album takes that line out; an empty cover keeps the one that is there, unless noCover. On false nothing changed, and `why` says it in the user's words.
bool writeTags(std::string& file, const SongTags& t, std::string& why);
std::string soundOf(const std::string& file);                        // only the bytes that are heard, to compare before and after
