// Requests through a libcurl that the user has on a Windows without TLS 1.2 (Core/Tls.h). Never less than TLS 1.2,
// and the server's certificate is always checked.
#pragma once
#include "Core/Net.h"

namespace fz::net::curl {

bool Load(const std::wstring& dll, const std::wstring& certificates, std::string& why);
Response Once(const Request& r);
bool WindowsKind();                // it uses Windows' own encryption, so it has TLS 1.2 only where Windows has it
bool Proof(std::string& why);      // a real connection to GitHub
std::string Name();                // "libcurl/8.5.0 OpenSSL/3.2.0 ..."

} // namespace fz::net::curl
