// mail/Imap.h - a small, synchronous IMAP4rev1 client (RFC 3501 + MOVE/UIDPLUS/SPECIAL-USE). One instance = one TLS
// connection = one logged-in account. All operations use UIDs. Not thread-safe: the owner serialises calls.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "net/Conn.h"

namespace om::imap {

struct Folder { std::string name, attrs; };                        // attrs: lower-case, e.g. "\\archive \\hasnochildren"
struct SelectInfo { uint32_t uidValidity = 0, uidNext = 0, exists = 0; };
struct Msg {
    uint32_t uid = 0; bool seen = false, flagged = false, answered = false;
    std::string internalDate, header, text, full; int64_t size = 0;
};

class Client {
public:
    bool connect(const std::string& host, int port, const net::Opts& o);        // implicit TLS (993)
    bool login(const std::string& user, const std::string& pass);
    bool list(std::vector<Folder>& out);
    bool select(const std::string& folder, SelectInfo& info);
    bool searchAll(std::vector<uint32_t>& uids);
    bool fetchHeaders(const std::vector<uint32_t>& uids, std::vector<Msg>& out, int snippetBytes = 1500);
    bool fetchFlags(std::vector<Msg>& out);                                      // UID + FLAGS of every message in the selected folder
    bool fetchFull(uint32_t uid, std::string& raw);
    bool setFlag(uint32_t uid, const std::string& flag, bool on);                // e.g. "\\Seen"
    bool moveTo(uint32_t uid, const std::string& dest);                          // UID MOVE, or COPY + \Deleted + EXPUNGE
    bool remove(uint32_t uid);                                                   // \Deleted + expunge (selected folder)
    bool append(const std::string& folder, const std::string& flags, const std::string& data);
    bool create(const std::string& folder);
    bool noop();
    // IMAP IDLE (RFC 2177): the server pushes "* n EXISTS" and friends the moment the selected folder changes.
    bool idleBegin();                                                            // sends IDLE and waits for the "+" continuation
    int  idleWait(int sliceMs);                                                  // 1 = the folder changed, 0 = nothing within sliceMs, -1 = connection lost
    bool idleEnd();                                                              // DONE, then reads up to the tagged OK

    bool hasCap(const std::string& c) const;
    bool connected() const { return m_c.isOpen(); }
    void close() { m_c.close(); }
    const std::string& error() const { return m_err; }

private:
    struct Resp { bool ok = false; std::string status; std::vector<std::string> lines, lits; };
    bool exec(const std::string& cmd, Resp& r);
    bool readResponse(const std::string& tag, Resp& r);
    bool fail(const std::string& m) { m_err = m; return false; }
    static std::string quote(const std::string& s);

    net::Conn m_c; std::string m_err, m_caps, m_idleTag; int m_tag = 0;
};

} // namespace om::imap
