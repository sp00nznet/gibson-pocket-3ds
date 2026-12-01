// SSH over libssh2: connect, host key check against sdmc:/3ds/gibson-pocket/known_hosts, password or key
// auth, a pty shell, and a second exec channel every 2 s for the SPECS and NET panels.
#pragma once
#include <stdbool.h>
#include <stddef.h>

#define GP_DIR "sdmc:/3ds/gibson-pocket"

typedef struct {
	char name[32], addr[64], user[32], pass[64], key[128];
	int port;
} Host;

enum { HK_MATCH, HK_NEW, HK_CHANGED, HK_ERROR };

typedef struct { char name[16]; unsigned long long rx, tx; } Iface;

typedef struct {
	bool valid;
	char cpu_model[64], hostname[64], kernel[64];
	int cores;
	float load[3], cpu_pct;
	unsigned long long cpu_busy, cpu_all;          // the last /proc/stat sample
	long mem_total_kb, mem_avail_kb, swap_total_kb, swap_free_kb;
	long disk_total_kb, disk_used_kb;
	double uptime_s;
	Iface ifs[8];
	int nifs;
	int rtt_ms;
	// the session's own traffic, bytes a second over the last 60 s
	unsigned rx_hist[60], tx_hist[60], rtt_hist[60];
	int hist_at;
	unsigned long long rx_total, tx_total;
} Stats;

extern Stats stats;

// connect and handshake; HK_* from the host key check; fingerprint gets "SHA256:...", keytype e.g. "ecdsa-sha2-nistp256"
int ssh_open(const Host *h, char *err, size_t errcap, char *fp, size_t fpcap, char *keytype, size_t ktcap);
bool ssh_trust(void);                                  // add the host key to known_hosts (after the user said yes)
bool ssh_auth(const Host *h, const char *password, char *err, size_t errcap);
bool ssh_shell(int cols, int rows, char *err, size_t errcap);
void ssh_resize(int cols, int rows);
void ssh_send(const char *bytes, size_t len);          // queued; written by ssh_pump
int ssh_pump(void (*feed)(const char *, size_t));     // 0 = fine, -1 = the session ended
void ssh_close(void);
bool ssh_connected(void);
