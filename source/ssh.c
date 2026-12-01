#include "ssh.h"
#include <3ds.h>
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <libssh2.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include "betaline.h"

#define KNOWN_HOSTS GP_DIR "/known_hosts"

Stats stats;
static int sock = -1;
static LIBSSH2_SESSION *sess;
static LIBSSH2_CHANNEL *shell;
static char host_spec[96];
static const char *hk_key;
static size_t hk_len;
static int hk_type;
static char *outq;
static size_t outq_len, outq_cap;
static bool resize_pending;
static int want_cols, want_rows;

bool ssh_connected(void) { return shell != NULL; }

static void fail(char *err, size_t cap, const char *what) {
	char *msg = NULL;
	int rc = sess ? libssh2_session_last_error(sess, &msg, NULL, 0) : 0;
	snprintf(err, cap, "%s%s%s", what, msg && *msg ? ": " : "", msg && *msg ? msg : "");
	beta_log("ssh %s (rc %d)", err, rc);
}

static int dial(const char *addr, int port, char *err, size_t cap) {
	struct addrinfo hints = { .ai_family = AF_INET, .ai_socktype = SOCK_STREAM }, *res = NULL;
	char ps[8];
	snprintf(ps, sizeof ps, "%d", port);
	if (getaddrinfo(addr, ps, &hints, &res) || !res) { snprintf(err, cap, "can't resolve %s", addr); return -1; }
	int s = socket(AF_INET, SOCK_STREAM, IPPROTO_IP);
	if (s < 0) { freeaddrinfo(res); snprintf(err, cap, "no socket (%d)", errno); return -1; }
	fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
	int rc = connect(s, res->ai_addr, res->ai_addrlen);
	freeaddrinfo(res);
	if (rc < 0 && errno != EINPROGRESS && errno != EAGAIN && errno != EALREADY) { close(s); snprintf(err, cap, "connect failed (%d)", errno); return -1; }
	if (rc < 0) {   // wait up to 8 s, so a host that doesn't answer doesn't hang the console
		struct pollfd pf = { .fd = s, .events = POLLOUT };
		if (poll(&pf, 1, 8000) <= 0 || (pf.revents & (POLLERR | POLLHUP))) {
			close(s); snprintf(err, cap, "no answer from %s:%d", addr, port); return -1;
		}
		int soerr = 0;
		socklen_t sl = sizeof soerr;
		if (getsockopt(s, SOL_SOCKET, SO_ERROR, &soerr, &sl) == 0 && soerr) {
			close(s); snprintf(err, cap, "connect refused (%d)", soerr); return -1;
		}
	}
	fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) & ~O_NONBLOCK);
	return s;
}

static void b64(const unsigned char *in, int n, char *out) {
	static const char t[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	int o = 0;
	for (int i = 0; i < n; i += 3) {
		unsigned v = in[i] << 16 | (i + 1 < n ? in[i + 1] << 8 : 0) | (i + 2 < n ? in[i + 2] : 0);
		out[o++] = t[v >> 18 & 63];
		out[o++] = t[v >> 12 & 63];
		if (i + 1 < n) out[o++] = t[v >> 6 & 63];
		if (i + 2 < n) out[o++] = t[v & 63];
	}
	out[o] = 0;   // no padding, like ssh-keygen -l
}

static const char *type_name(int t) {
	switch (t) {
	case LIBSSH2_HOSTKEY_TYPE_RSA: return "ssh-rsa";
	case LIBSSH2_HOSTKEY_TYPE_ECDSA_256: return "ecdsa-sha2-nistp256";
	case LIBSSH2_HOSTKEY_TYPE_ECDSA_384: return "ecdsa-sha2-nistp384";
	case LIBSSH2_HOSTKEY_TYPE_ECDSA_521: return "ecdsa-sha2-nistp521";
	case LIBSSH2_HOSTKEY_TYPE_ED25519: return "ssh-ed25519";
	default: return "unknown";
	}
}

static int key_bit(int t) {
	switch (t) {
	case LIBSSH2_HOSTKEY_TYPE_RSA: return LIBSSH2_KNOWNHOST_KEY_SSHRSA;
	case LIBSSH2_HOSTKEY_TYPE_ECDSA_256: return LIBSSH2_KNOWNHOST_KEY_ECDSA_256;
	case LIBSSH2_HOSTKEY_TYPE_ECDSA_384: return LIBSSH2_KNOWNHOST_KEY_ECDSA_384;
	case LIBSSH2_HOSTKEY_TYPE_ECDSA_521: return LIBSSH2_KNOWNHOST_KEY_ECDSA_521;
	case LIBSSH2_HOSTKEY_TYPE_ED25519: return LIBSSH2_KNOWNHOST_KEY_ED25519;
	default: return LIBSSH2_KNOWNHOST_KEY_UNKNOWN;
	}
}

int ssh_open(const Host *h, char *err, size_t cap, char *fp, size_t fpcap, char *kt, size_t ktcap) {
	ssh_close();
	memset(&stats, 0, sizeof stats);
	sock = dial(h->addr, h->port, err, cap);
	if (sock < 0) { beta_log("ssh %s", err); return HK_ERROR; }
	sess = libssh2_session_init();
	libssh2_session_set_blocking(sess, 1);
	libssh2_session_set_timeout(sess, 15000);
	if (libssh2_session_handshake(sess, sock)) { fail(err, cap, "handshake failed"); ssh_close(); return HK_ERROR; }
	hk_key = libssh2_session_hostkey(sess, &hk_len, &hk_type);
	const char *hash = libssh2_hostkey_hash(sess, LIBSSH2_HOSTKEY_HASH_SHA256);
	char enc[64];
	b64((const unsigned char *)hash, 32, enc);
	snprintf(fp, fpcap, "SHA256:%s", enc);
	snprintf(kt, ktcap, "%s", type_name(hk_type));
	if (h->port == 22) snprintf(host_spec, sizeof host_spec, "%s", h->addr);
	else snprintf(host_spec, sizeof host_spec, "[%s]:%d", h->addr, h->port);
	beta_log("ssh connected %s %s %s", host_spec, kt, fp);

	LIBSSH2_KNOWNHOSTS *kh = libssh2_knownhost_init(sess);
	libssh2_knownhost_readfile(kh, KNOWN_HOSTS, LIBSSH2_KNOWNHOST_FILE_OPENSSH);
	struct libssh2_knownhost *found = NULL;
	int r = libssh2_knownhost_checkp(kh, h->addr, h->port, hk_key, hk_len,
		LIBSSH2_KNOWNHOST_TYPE_PLAIN | LIBSSH2_KNOWNHOST_KEYENC_RAW | key_bit(hk_type), &found);
	libssh2_knownhost_free(kh);
	if (r == LIBSSH2_KNOWNHOST_CHECK_MATCH) return HK_MATCH;
	if (r == LIBSSH2_KNOWNHOST_CHECK_NOTFOUND) return HK_NEW;
	if (r == LIBSSH2_KNOWNHOST_CHECK_MISMATCH) {
		snprintf(err, cap, "HOST KEY CHANGED for %s. refused. if you expected it, delete its line in known_hosts", host_spec);
		beta_log("ssh host key mismatch %s", host_spec);
		ssh_close();
		return HK_CHANGED;
	}
	snprintf(err, cap, "host key check failed (%d)", r);
	ssh_close();
	return HK_ERROR;
}

bool ssh_trust(void) {
	if (!sess) return false;
	LIBSSH2_KNOWNHOSTS *kh = libssh2_knownhost_init(sess);
	libssh2_knownhost_readfile(kh, KNOWN_HOSTS, LIBSSH2_KNOWNHOST_FILE_OPENSSH);
	int rc = libssh2_knownhost_addc(kh, host_spec, NULL, hk_key, hk_len, NULL, 0,
		LIBSSH2_KNOWNHOST_TYPE_PLAIN | LIBSSH2_KNOWNHOST_KEYENC_RAW | key_bit(hk_type), NULL);
	if (!rc) rc = libssh2_knownhost_writefile(kh, KNOWN_HOSTS, LIBSSH2_KNOWNHOST_FILE_OPENSSH);
	libssh2_knownhost_free(kh);
	beta_log("ssh trusted %s rc %d", host_spec, rc);
	return rc == 0;
}

bool ssh_auth(const Host *h, const char *pw, char *err, size_t cap) {
	if (h->key[0]) {
		char path[192];
		snprintf(path, sizeof path, "%s%s", h->key[0] == '/' || !strncmp(h->key, "sdmc:", 5) ? "" : GP_DIR "/", h->key);
		if (!libssh2_userauth_publickey_fromfile(sess, h->user, NULL, path, NULL)) { beta_log("ssh auth key ok"); return true; }
		beta_log("ssh key auth failed (%s), trying the password", path);
	}
	if (pw && *pw && !libssh2_userauth_password(sess, h->user, pw)) { beta_log("ssh auth password ok"); return true; }
	fail(err, cap, "login refused");
	return false;
}

bool ssh_shell(int cols, int rows, char *err, size_t cap) {
	shell = libssh2_channel_open_session(sess);
	if (!shell) { fail(err, cap, "no channel"); return false; }
	if (libssh2_channel_request_pty_ex(shell, "xterm-256color", 14, NULL, 0, cols, rows, 0, 0)) {
		fail(err, cap, "no pty"); return false;
	}
	if (libssh2_channel_shell(shell)) { fail(err, cap, "no shell"); return false; }
	libssh2_keepalive_config(sess, 1, 30);
	libssh2_session_set_blocking(sess, 0);
	beta_log("ssh shell %dx%d", cols, rows);
	return true;
}

void ssh_resize(int cols, int rows) { want_cols = cols; want_rows = rows; resize_pending = true; }

void ssh_send(const char *b, size_t n) {
	if (!shell) return;
	if (outq_len + n > outq_cap) {
		outq_cap = (outq_len + n) * 2 + 256;
		outq = realloc(outq, outq_cap);
	}
	memcpy(outq + outq_len, b, n);
	outq_len += n;
}

// ---- the second exec channel: SPECS and NET
enum { ST_IDLE, ST_OPEN, ST_EXEC, ST_READ, ST_CLOSE, ST_FREE };
static int st_state;
static LIBSSH2_CHANNEL *st_ch;
static u64 st_next, st_t0, sec_next;
static char st_buf[8192];
static int st_len;
static unsigned sec_rx, sec_tx;

static const char STATS_CMD[] =
	"cat /proc/loadavg; echo ---; grep -m1 'model name' /proc/cpuinfo; nproc; echo ---; "
	"grep -E '^(MemTotal|MemAvailable|SwapTotal|SwapFree):' /proc/meminfo; echo ---; df -Pk / | tail -1; echo ---; "
	"cat /proc/uptime; echo ---; tail -n +3 /proc/net/dev; echo ---; uname -nr; echo ---; head -1 /proc/stat";

static void parse_stats(char *s) {
	char *sec[8] = { 0 };
	int n = 0;
	sec[n++] = s;
	for (char *p = s; (p = strstr(p, "---\n")) && n < 8; ) { *p = 0; p += 4; sec[n++] = p; }
	if (n < 8) return;
	sscanf(sec[0], "%f %f %f", &stats.load[0], &stats.load[1], &stats.load[2]);
	char *m = strstr(sec[1], ": ");
	if (m) { sscanf(m + 2, "%63[^\n]", stats.cpu_model); m = strchr(m, '\n'); }
	stats.cores = m ? atoi(m + 1) : 0;
	for (char *l = sec[2]; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
		long v = 0;
		char k[32];
		if (sscanf(l, "%31[^:]: %ld", k, &v) != 2) continue;
		if (!strcmp(k, "MemTotal")) stats.mem_total_kb = v;
		else if (!strcmp(k, "MemAvailable")) stats.mem_avail_kb = v;
		else if (!strcmp(k, "SwapTotal")) stats.swap_total_kb = v;
		else if (!strcmp(k, "SwapFree")) stats.swap_free_kb = v;
	}
	sscanf(sec[3], "%*s %ld %ld", &stats.disk_total_kb, &stats.disk_used_kb);
	sscanf(sec[4], "%lf", &stats.uptime_s);
	stats.nifs = 0;
	for (char *l = sec[5]; l && *l && stats.nifs < 8; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
		Iface *f = &stats.ifs[stats.nifs];
		unsigned long long rx, tx, skip;
		char name[32];
		if (sscanf(l, " %31[^:]: %llu %llu %llu %llu %llu %llu %llu %llu %llu", name, &rx, &skip, &skip, &skip,
			&skip, &skip, &skip, &skip, &tx) == 10) {
			snprintf(f->name, sizeof f->name, "%.15s", name);
			f->rx = rx; f->tx = tx;
			stats.nifs++;
		}
	}
	sscanf(sec[6], "%63s %63s", stats.hostname, stats.kernel);
	unsigned long long v[8] = { 0 };
	if (sscanf(sec[7], "cpu %llu %llu %llu %llu %llu %llu %llu %llu", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7]) >= 4) {
		unsigned long long all = 0, idle = v[3] + v[4];
		for (int i = 0; i < 8; i++) all += v[i];
		if (stats.cpu_all && all > stats.cpu_all)
			stats.cpu_pct = 100.0f * (1.0f - (float)(idle - (stats.cpu_all - stats.cpu_busy)) / (all - stats.cpu_all));
		stats.cpu_all = all;
		stats.cpu_busy = all - idle;   // stored so the next sample can take the idle delta
	}
	if (stats.cpu_pct < 0) stats.cpu_pct = 0;
	stats.valid = true;
}

static void stats_step(void) {
	u64 now = osGetTime();
	if (now >= sec_next) {   // one history slot a second
		sec_next = now + 1000;
		stats.rx_hist[stats.hist_at] = sec_rx;
		stats.tx_hist[stats.hist_at] = sec_tx;
		stats.rtt_hist[stats.hist_at] = stats.rtt_ms;
		stats.hist_at = (stats.hist_at + 1) % 60;
		sec_rx = sec_tx = 0;
	}
	for (int guard = 0; guard < 4; guard++) {
		int rc;
		switch (st_state) {
		case ST_IDLE:
			if (now < st_next) return;
			st_t0 = now;
			st_state = ST_OPEN;
			break;
		case ST_OPEN:
			st_ch = libssh2_channel_open_session(sess);
			if (!st_ch) {
				if (libssh2_session_last_errno(sess) == LIBSSH2_ERROR_EAGAIN) return;
				st_state = ST_IDLE; st_next = now + 5000; return;
			}
			stats.rtt_ms = (int)(osGetTime() - st_t0);   // one round trip: the open request and its answer
			st_state = ST_EXEC;
			break;
		case ST_EXEC:
			rc = libssh2_channel_exec(st_ch, STATS_CMD);
			if (rc == LIBSSH2_ERROR_EAGAIN) return;
			st_len = 0;
			st_state = rc ? ST_CLOSE : ST_READ;
			break;
		case ST_READ:
			for (;;) {
				rc = libssh2_channel_read(st_ch, st_buf + st_len, sizeof st_buf - 1 - st_len);
				if (rc > 0) { st_len += rc; sec_rx += rc; stats.rx_total += rc; if (st_len >= (int)sizeof st_buf - 1) break; continue; }
				break;
			}
			if (rc == LIBSSH2_ERROR_EAGAIN && !libssh2_channel_eof(st_ch)) return;
			st_buf[st_len] = 0;
			parse_stats(st_buf);
			st_state = ST_CLOSE;
			break;
		case ST_CLOSE:
			if (libssh2_channel_close(st_ch) == LIBSSH2_ERROR_EAGAIN) return;
			st_state = ST_FREE;
			break;
		case ST_FREE:
			if (libssh2_channel_free(st_ch) == LIBSSH2_ERROR_EAGAIN) return;
			st_ch = NULL;
			st_state = ST_IDLE;
			st_next = now + 2000;
			return;
		}
	}
}

int ssh_pump(void (*feed)(const char *, size_t)) {
	if (!shell) return -1;
	if (resize_pending) {
		int rc = libssh2_channel_request_pty_size(shell, want_cols, want_rows);
		if (rc != LIBSSH2_ERROR_EAGAIN) { resize_pending = false; beta_log("ssh resize %dx%d rc %d", want_cols, want_rows, rc); }
	}
	while (outq_len) {
		ssize_t n = libssh2_channel_write(shell, outq, outq_len);
		if (n != (ssize_t)outq_len) beta_log("ssh write %d of %d", (int)n, (int)outq_len);
		if (n == LIBSSH2_ERROR_EAGAIN) break;
		if (n < 0) { beta_log("ssh write error %d", (int)n); return -1; }
		memmove(outq, outq + n, outq_len - n);
		outq_len -= n;
		sec_tx += n; stats.tx_total += n;
	}
	static char buf[16384];
	for (int i = 0; i < 8; i++) {   // up to 128 KB a frame, so a flood can't starve input
		ssize_t n = libssh2_channel_read(shell, buf, sizeof buf);
		if (n > 0) { feed(buf, n); sec_rx += n; stats.rx_total += n; continue; }
		if (n == LIBSSH2_ERROR_EAGAIN || n == 0) break;
		beta_log("ssh read error %d", (int)n);
		return -1;
	}
	if (libssh2_channel_eof(shell)) { beta_log("ssh shell eof"); return -1; }
	int next;
	if (libssh2_keepalive_send(sess, &next) < 0 && libssh2_session_last_errno(sess) != LIBSSH2_ERROR_EAGAIN) {
		beta_log("ssh keepalive failed");
		return -1;
	}
	stats_step();
	return 0;
}

void ssh_close(void) {
	if (sess) libssh2_session_set_blocking(sess, 1);
	if (sess) libssh2_session_set_timeout(sess, 2000);   // a dead link shouldn't hang the goodbye
	if (st_ch) { libssh2_channel_free(st_ch); st_ch = NULL; }
	st_state = ST_IDLE;
	if (shell) { libssh2_channel_free(shell); shell = NULL; }
	if (sess) { libssh2_session_disconnect(sess, "bye"); libssh2_session_free(sess); sess = NULL; }
	if (sock >= 0) { close(sock); sock = -1; }
	outq_len = 0;
	resize_pending = false;
}
