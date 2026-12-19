#include "net/Conn.h"
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/error.h>
#include <mbedtls/net_sockets.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>
#include <psa/crypto.h>
#include <sys/stat.h>
#include <cstring>

namespace om::net {

struct Conn::Impl {
    mbedtls_net_context net;
    mbedtls_ssl_context ssl;
    mbedtls_ssl_config conf;
    mbedtls_x509_crt ca;
    mbedtls_entropy_context entropy;
    mbedtls_ctr_drbg_context drbg;
    bool tls = false, opened = false, sslInit = false;
    std::string host, buf, err;
    Opts opts;
    Impl() { mbedtls_net_init(&net); mbedtls_x509_crt_init(&ca); mbedtls_entropy_init(&entropy); mbedtls_ctr_drbg_init(&drbg); }

    static std::string mbedErr(int rc) { char b[160]; mbedtls_strerror(rc, b, sizeof b); return std::string(b) + " (" + std::to_string(rc) + ")"; }

    int rawRead(unsigned char* p, size_t n) {
        if (tls) {
            for (;;) {
                const int rc = mbedtls_ssl_read(&ssl, p, n);
                if (rc == MBEDTLS_ERR_SSL_WANT_READ || rc == MBEDTLS_ERR_SSL_WANT_WRITE) continue;
                return rc;
            }
        }
        return mbedtls_net_recv_timeout(&net, p, n, (uint32_t)opts.timeoutMs);
    }
    bool fill() {
        unsigned char tmp[8192];
        const int rc = rawRead(tmp, sizeof tmp);
        if (rc == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY || rc == 0) { err = "connection closed by server"; return false; }
        if (rc == MBEDTLS_ERR_SSL_TIMEOUT || rc == MBEDTLS_ERR_NET_RECV_FAILED) { err = "timed out"; return false; }
        if (rc < 0) { err = mbedErr(rc); return false; }
        buf.append((char*)tmp, (size_t)rc);
        return true;
    }
    void loadRoots() {
        static const char* files[] = {"/etc/ssl/certs/ca-certificates.crt", "/etc/pki/tls/certs/ca-bundle.crt", "/etc/ssl/cert.pem"};
        static const char* dirs[] = {"/apex/com.android.conscrypt/cacerts", "/system/etc/security/cacerts", "/etc/security/cacerts"};
        struct stat st;
        for (const char* f : files) if (::stat(f, &st) == 0) mbedtls_x509_crt_parse_file(&ca, f);
        for (const char* d : dirs) if (::stat(d, &st) == 0) mbedtls_x509_crt_parse_path(&ca, d);
        if (!opts.caFile.empty()) mbedtls_x509_crt_parse_file(&ca, opts.caFile.c_str());
    }
    bool handshake() {
        static bool psa = (psa_crypto_init() == PSA_SUCCESS); (void)psa;
        if (mbedtls_ctr_drbg_seed(&drbg, mbedtls_entropy_func, &entropy, (const unsigned char*)"ozoramail", 9) != 0) { err = "entropy source unavailable"; return false; }
        loadRoots();
        if (!sslInit) { mbedtls_ssl_init(&ssl); mbedtls_ssl_config_init(&conf); sslInit = true; }
        int rc = mbedtls_ssl_config_defaults(&conf, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT);
        if (rc) { err = mbedErr(rc); return false; }
        mbedtls_ssl_conf_authmode(&conf, MBEDTLS_SSL_VERIFY_REQUIRED);               // always verify
        mbedtls_ssl_conf_ca_chain(&conf, &ca, nullptr);
        mbedtls_ssl_conf_rng(&conf, mbedtls_ctr_drbg_random, &drbg);
        mbedtls_ssl_conf_min_tls_version(&conf, MBEDTLS_SSL_VERSION_TLS1_2);
        mbedtls_ssl_conf_read_timeout(&conf, (uint32_t)opts.timeoutMs);
        if ((rc = mbedtls_ssl_setup(&ssl, &conf)) != 0) { err = mbedErr(rc); return false; }
        if ((rc = mbedtls_ssl_set_hostname(&ssl, host.c_str())) != 0) { err = mbedErr(rc); return false; }   // SNI + name check
        mbedtls_ssl_set_bio(&ssl, &net, mbedtls_net_send, mbedtls_net_recv, mbedtls_net_recv_timeout);
        while ((rc = mbedtls_ssl_handshake(&ssl)) != 0) {
            if (rc == MBEDTLS_ERR_SSL_WANT_READ || rc == MBEDTLS_ERR_SSL_WANT_WRITE) continue;
            err = "TLS handshake failed: " + mbedErr(rc);
            if (rc == MBEDTLS_ERR_X509_CERT_VERIFY_FAILED) {
                char vb[256]; mbedtls_x509_crt_verify_info(vb, sizeof vb, "", mbedtls_ssl_get_verify_result(&ssl));
                err += std::string(" - certificate rejected: ") + vb;
            }
            return false;
        }
        tls = true;
        return true;
    }
};

Conn::Conn() : m(new Impl) {}
Conn::~Conn() { close(); }
const std::string& Conn::lastError() const { return m->err; }
bool Conn::isOpen() const { return m->opened; }
void Conn::setReadTimeout(int ms) {
    m->opts.timeoutMs = ms;
    if (m->sslInit) mbedtls_ssl_conf_read_timeout(&m->conf, (uint32_t)ms);
}
bool Conn::timedOut() const { return m->err == "timed out"; }

bool Conn::open(const std::string& host, int port, bool implicitTls, const Opts& o, std::string& err) {
    close();
    m->host = host; m->opts = o; m->buf.clear();
    int rc = mbedtls_net_connect(&m->net, host.c_str(), std::to_string(port).c_str(), MBEDTLS_NET_PROTO_TCP);
    if (rc != 0) { err = "cannot connect to " + host + ":" + std::to_string(port) + " - " + Impl::mbedErr(rc); m->err = err; return false; }
    m->opened = true;
    if (implicitTls && !m->handshake()) { err = m->err; close(); return false; }
    return true;
}

bool Conn::startTls(std::string& err) {
    if (!m->opened) { err = "not connected"; return false; }
    if (!m->handshake()) { err = m->err; return false; }
    m->buf.clear();
    return true;
}

bool Conn::write(const std::string& data) {
    size_t off = 0;
    while (off < data.size()) {
        const unsigned char* p = (const unsigned char*)data.data() + off; const size_t n = data.size() - off;
        int rc = m->tls ? mbedtls_ssl_write(&m->ssl, p, n) : mbedtls_net_send(&m->net, p, n);
        if (rc == MBEDTLS_ERR_SSL_WANT_READ || rc == MBEDTLS_ERR_SSL_WANT_WRITE) continue;
        if (rc <= 0) { m->err = "write failed: " + Impl::mbedErr(rc); return false; }
        off += (size_t)rc;
    }
    return true;
}

bool Conn::readLine(std::string& out) {
    m->err.clear();
    for (;;) {
        const size_t nl = m->buf.find('\n');
        if (nl != std::string::npos) {
            out = m->buf.substr(0, nl); m->buf.erase(0, nl + 1);
            if (!out.empty() && out.back() == '\r') out.pop_back();
            return true;
        }
        if (!m->fill()) return false;
    }
}

bool Conn::readBytes(size_t n, std::string& out) {
    while (m->buf.size() < n) if (!m->fill()) return false;
    out = m->buf.substr(0, n); m->buf.erase(0, n);
    return true;
}

void Conn::close() {
    if (m->tls) mbedtls_ssl_close_notify(&m->ssl);
    if (m->sslInit) { mbedtls_ssl_free(&m->ssl); mbedtls_ssl_config_free(&m->conf); m->sslInit = false; }
    mbedtls_net_free(&m->net);
    mbedtls_ctr_drbg_free(&m->drbg); mbedtls_entropy_free(&m->entropy); mbedtls_x509_crt_free(&m->ca);
    mbedtls_ctr_drbg_init(&m->drbg); mbedtls_entropy_init(&m->entropy); mbedtls_x509_crt_init(&m->ca);
    m->tls = m->opened = false; m->buf.clear();
}

} // namespace om::net
