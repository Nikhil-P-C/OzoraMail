#include "mail/Smtp.h"
#include "core/Util.h"
#include "mail/Mime.h"

namespace om::smtp {

// Reads one (possibly multi-line) reply. Returns the numeric code, or -1 on I/O failure.
static int reply(net::Conn& c, std::string& text) {
    text.clear(); std::string line;
    for (;;) {
        if (!c.readLine(line)) return -1;
        text += line + "\n";
        if (line.size() < 4 || line[3] != '-') return std::atoi(line.c_str());
    }
}

bool send(const std::string& host, int port, const net::Opts& o, const std::string& user, const std::string& pass,
          const std::string& from, const std::vector<std::string>& rcpts, const std::string& raw, std::string& err) {
    net::Conn c; std::string t;
    auto expect = [&](int want, const char* what) {
        const int code = reply(c, t);
        if (code == want) return true;
        err = code < 0 ? std::string("connection lost during ") + what + ": " + c.lastError() : std::string(what) + " rejected: " + trim(t);
        return false;
    };
    auto cmd = [&](const std::string& line, int want, const char* what) { return c.write(line + "\r\n") && expect(want, what); };

    if (!c.open(host, port, false, o, err)) return false;
    if (!expect(220, "greeting")) return false;
    if (!cmd("EHLO ozoramail.local", 250, "EHLO")) return false;
    if (!cmd("STARTTLS", 220, "STARTTLS")) return false;
    if (!c.startTls(err)) return false;                                    // verifies the certificate for `host`
    if (!cmd("EHLO ozoramail.local", 250, "EHLO")) return false;
    const std::string plain = std::string("\0", 1) + user + std::string("\0", 1) + pass;
    if (!cmd("AUTH PLAIN " + mime::b64encode(plain), 235, "login")) { if (err.find("rejected") != std::string::npos) err = "SMTP login rejected - check the address and password"; return false; }
    if (!cmd("MAIL FROM:<" + from + ">", 250, "sender")) return false;
    for (const std::string& r : rcpts) if (!cmd("RCPT TO:<" + r + ">", 250, ("recipient " + r).c_str())) { if (err.empty()) err = "recipient rejected"; return false; }
    if (!cmd("DATA", 354, "DATA")) return false;
    std::string body; body.reserve(raw.size() + 64);                        // dot-stuffing
    bool lineStart = true;
    for (char ch : raw) { if (lineStart && ch == '.') body += '.'; body += ch; lineStart = ch == '\n'; }
    if (body.size() < 2 || body.compare(body.size() - 2, 2, "\r\n") != 0) body += "\r\n";
    if (!c.write(body + ".\r\n") || !expect(250, "message")) return false;
    c.write("QUIT\r\n");
    return true;
}

} // namespace om::smtp
