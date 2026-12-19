// net/Conn.h - a blocking TCP connection that can be upgraded to TLS (mbedTLS), with line / byte reading for IMAP and SMTP.
// Certificates are always verified against the system trust store and the host name; there is no switch to turn that off
// (tests supply their own CA through Opts::caFile).
#pragma once
#include <memory>
#include <string>

namespace om::net {

struct Opts {
    std::string caFile;            // extra CA bundle (PEM) trusted in addition to the system roots - used by tests / private CAs
    int timeoutMs = 25000;         // per read
};

class Conn {
public:
    Conn();
    ~Conn();
    Conn(const Conn&) = delete;
    Conn& operator=(const Conn&) = delete;

    bool open(const std::string& host, int port, bool implicitTls, const Opts& o, std::string& err);
    bool startTls(std::string& err);                       // STARTTLS: handshake on the already open socket
    bool write(const std::string& data);
    bool readLine(std::string& out);                       // one line without its CRLF; false on EOF / timeout / error
    bool readBytes(size_t n, std::string& out);
    bool isOpen() const;
    void setReadTimeout(int ms);                           // per read from now on (IDLE waits in short slices)
    bool timedOut() const;                                 // the last failed read was only a timeout: the connection is fine
    void close();
    const std::string& lastError() const;

private:
    struct Impl;
    std::unique_ptr<Impl> m;
};

} // namespace om::net
