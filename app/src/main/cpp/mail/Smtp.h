// mail/Smtp.h - SMTP submission client: connect on 587, EHLO, STARTTLS (certificate verified), AUTH PLAIN, send.
#pragma once
#include <string>
#include <vector>
#include "net/Conn.h"

namespace om::smtp {

// `rawMessage` is the complete RFC 5322 message (CRLF line endings). Returns false and fills `err` on any failure.
bool send(const std::string& host, int port, const net::Opts& o, const std::string& user, const std::string& pass,
          const std::string& envelopeFrom, const std::vector<std::string>& recipients, const std::string& rawMessage, std::string& err);

} // namespace om::smtp
