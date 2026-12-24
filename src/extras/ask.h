// What a phone or another browser asks of Peek, over plain HTTP. Only reading and rules here, no sockets, so all of it is tested.
#pragma once
#include <map>
#include <string>

struct WebAsk { std::string method, path; std::map<std::string, std::string> head, query; long long length = 0; };   // names in `head` are small letters
int readAsk(const std::string& bytes, WebAsk& out);              // how many bytes the head took. 0: more is needed, -1: not a request Peek answers
std::string webDecode(const std::string& s);
bool goodHost(const std::string& host, int port);                // a number, never a name: a website can't point its own name at Peek
bool homeNetwork(unsigned long ip);                              // an address of this PC or its own network, never one from the internet. In the PC's byte order
std::string cookieOf(const WebAsk& a, const std::string& name);
std::string safeName(const std::string& utf8);                   // a file name from a phone, with nothing in it that means something to Windows
struct Pairing { std::string code; unsigned long long until = 0; int left = 0; bool open(unsigned long long now) const { return !code.empty() && now < until && left > 0; } bool guess(const std::string& c, unsigned long long now); };   // works once, for two minutes, five tries
