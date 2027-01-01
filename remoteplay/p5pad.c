// SPDX-License-Identifier: AGPL-3.0-only
//
// p5rp - Remote Play session helper for P5 Manager, built on libchiaki
// (chiaki-ng, AGPL-3.0). One process holds one session with a console.
//
// Adapted from quatrixone/p5-manager rpnative/p5rp.c for p5plug.
#include <chiaki/session.h>
#include <chiaki/base64.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static atomic_int regist_done, connected, quit_seen;
static void event_cb(ChiakiEvent *event, void *user)
{
    (void)user;
    if(event->type == CHIAKI_EVENT_CONNECTED) connected = 1;
    if(event->type == CHIAKI_EVENT_QUIT || event->type == CHIAKI_EVENT_LOGIN_PIN_REQUEST) quit_seen = 1;
}

static void cantdisplay_cb(void *user, bool blocked)
{
    (void)user;
    if(blocked) quit_seen = 1;
}

static const struct { const char *name; uint32_t bit; } BUTTONS[] = {
	{ "cross", CHIAKI_CONTROLLER_BUTTON_CROSS }, { "moon", CHIAKI_CONTROLLER_BUTTON_MOON }, { "circle", CHIAKI_CONTROLLER_BUTTON_MOON },
	{ "box", CHIAKI_CONTROLLER_BUTTON_BOX }, { "square", CHIAKI_CONTROLLER_BUTTON_BOX },
	{ "pyramid", CHIAKI_CONTROLLER_BUTTON_PYRAMID }, { "triangle", CHIAKI_CONTROLLER_BUTTON_PYRAMID },
	{ "left", CHIAKI_CONTROLLER_BUTTON_DPAD_LEFT }, { "right", CHIAKI_CONTROLLER_BUTTON_DPAD_RIGHT },
	{ "up", CHIAKI_CONTROLLER_BUTTON_DPAD_UP }, { "down", CHIAKI_CONTROLLER_BUTTON_DPAD_DOWN },
	{ "l1", CHIAKI_CONTROLLER_BUTTON_L1 }, { "r1", CHIAKI_CONTROLLER_BUTTON_R1 },
	{ "l3", CHIAKI_CONTROLLER_BUTTON_L3 }, { "r3", CHIAKI_CONTROLLER_BUTTON_R3 },
	{ "options", CHIAKI_CONTROLLER_BUTTON_OPTIONS }, { "share", CHIAKI_CONTROLLER_BUTTON_SHARE },
	{ "touchpad", CHIAKI_CONTROLLER_BUTTON_TOUCHPAD }, { "ps", CHIAKI_CONTROLLER_BUTTON_PS },
};

static const char *arg_value(int argc, char **argv, const char *name, const char *fallback)
{
	for(int i = 1; i + 1 < argc; i++) if(!strcmp(argv[i], name)) return argv[i + 1];
	return fallback;
}
// ── regist ───────────────────────────────────────────────────────────────

static void hex_out(const uint8_t *b, size_t n, char *out)
{
	static const char digits[] = "0123456789abcdef";
	for(size_t i = 0; i < n; i++) { out[2 * i] = digits[b[i] >> 4]; out[2 * i + 1] = digits[b[i] & 15]; }
	out[2 * n] = 0;
}

// Report only fixed categories. Never forward the console's raw log.
static void regist_log(ChiakiLogLevel level, const char *msg, void *user)
{
    (void)level;
    (void)user;
    if(!strcmp(msg, "Regist search failed")) fputs("search\n", stderr);
    else if(strstr(msg, "Reported Application Reason: 0x80108b02")) fputs("account\n", stderr);
    else if(strstr(msg, "Reported Application Reason: 0x80108b09")) fputs("registration\n", stderr);
    else if(strstr(msg, "Reported Application Reason: 0x80108b10")) fputs("busy\n", stderr);
    else if(strstr(msg, "Regist received HTTP code")) fputs("refused\n", stderr);
}

static void regist_cb(ChiakiRegistEvent *event, void *user)
{
	(void)user;
	if(event->type == CHIAKI_REGIST_EVENT_TYPE_FINISHED_SUCCESS && event->registered_host)
	{
		ChiakiRegisteredHost *h = event->registered_host;
		// The regist key comes padded with zeros to its full size.
		size_t key_len = 0;
		while(key_len < sizeof h->rp_regist_key && h->rp_regist_key[key_len]) key_len++;
		char regist_key[2 * sizeof h->rp_regist_key + 1], rp_key[2 * sizeof h->rp_key + 1], mac[2 * sizeof h->server_mac + 1];
		char nickname[sizeof h->server_nickname + 1];
		hex_out((const uint8_t *)h->rp_regist_key, key_len, regist_key);
		hex_out(h->rp_key, sizeof h->rp_key, rp_key);
		hex_out(h->server_mac, sizeof h->server_mac, mac);
		memcpy(nickname, h->server_nickname, sizeof h->server_nickname);
		nickname[sizeof h->server_nickname] = 0;

		printf("{\"ok\":true,\"regist_key\":\"%s\",\"rp_key\":\"%s\",\"rp_key_type\":%u,\"mac\":\"%s\",\"target\":%d,\"nickname\":\"",
			regist_key, rp_key, (unsigned)h->rp_key_type, mac, (int)h->target);
		for(const unsigned char *p = (const unsigned char *)nickname; *p; p++)
		{
			if(*p == '"' || *p == '\\') { putchar('\\'); putchar(*p); }
			else if(*p >= 0x20) putchar(*p);
		}
		printf("\"}\n");
		fflush(stdout);
	}
	else
	{

		printf("{\"ok\":false,\"error\":\"%s\"}\n", event->type == CHIAKI_REGIST_EVENT_TYPE_FINISHED_CANCELED
			? "canceled" : "failed");
		fflush(stdout);
	}
	regist_done = 1;
}

// The account id: 8 bytes, given in base64 (as PSN's Remote Play id) or as
// the decimal number PSN reports, which is stored little endian.
static int parse_account_id(const char *s, uint8_t out[8])
{
	size_t n = strlen(s), i;
	for(i = 0; i < n && s[i] >= '0' && s[i] <= '9'; i++);
	if(n > 0 && i == n)
	{
		unsigned long long v = strtoull(s, NULL, 10);
		for(int k = 0; k < 8; k++) out[k] = (uint8_t)(v >> (8 * k));
		return 1;
	}
	size_t len = 8;
	return chiaki_base64_decode(s, n, out, &len) == CHIAKI_ERR_SUCCESS && len == 8;
}

static int regist_main(int argc, char **argv)
{
	const char *host = arg_value(argc, argv, "--host", NULL);
	const char *account = getenv("P5RP_ACCOUNT_ID");
	const char *pin = getenv("P5RP_PIN");
	ChiakiRegistInfo info;
	memset(&info, 0, sizeof info);
	if(!host || !account || !pin || strlen(pin) != 8 || !parse_account_id(account, info.psn_account_id))
	{
		fprintf(stderr, "usage: p5pad regist --host <ip>\n"
			"with P5RP_ACCOUNT_ID (base64 or decimal) and P5RP_PIN (8 digits) in the environment\n");
		return 2;
	}
	if(chiaki_lib_init() != CHIAKI_ERR_SUCCESS) { printf("{\"ok\":false,\"error\":\"library init failed\"}\n"); return 1; }
	ChiakiLog log;
	chiaki_log_init(&log, CHIAKI_LOG_ERROR, regist_log, NULL);
	info.target = CHIAKI_TARGET_PS5_1;
	info.host = host;
	info.broadcast = false;
	info.psn_online_id = NULL;
	info.pin = (uint32_t)strtoul(pin, NULL, 10);
	info.holepunch_info = NULL;
	info.rudp = NULL;
	ChiakiRegist regist;
	ChiakiErrorCode err = chiaki_regist_start(&regist, &log, &info, regist_cb, NULL);
	if(err != CHIAKI_ERR_SUCCESS)
	{
		printf("{\"ok\":false,\"error\":\"%s\"}\n", chiaki_error_string(err));
		return 1;
	}
	// The console answers within seconds or not at all.
	for(int i = 0; i < 300 && !regist_done; i++) usleep(100000);
	if(!regist_done)
	{
		chiaki_regist_stop(&regist);
		printf("{\"ok\":false,\"error\":\"the console did not answer - is it on and showing the PIN?\"}\n");
	}
	chiaki_regist_fini(&regist);
	return 0;
}

int main(int argc, char **argv)
{
    if(argc > 1 && !strcmp(argv[1], "regist")) return regist_main(argc, argv);
    const char *host = arg_value(argc, argv, "--host", NULL);
    const char *key = getenv("P5RP_REGIST_KEY");
    const char *morning = getenv("P5RP_MORNING");
    if(!host || !key || strlen(key) > 16 || !morning || strlen(morning) != 32) return 2;
    if(chiaki_lib_init() != CHIAKI_ERR_SUCCESS) return 1;
    ChiakiLog log;
    chiaki_log_init(&log, 0, NULL, NULL);
    ChiakiConnectInfo info = {0};
    info.host = host;
    info.ps5 = true;
    info.audio_video_disabled = CHIAKI_AUDIO_VIDEO_DISABLED;
    info.packet_loss_max = 0.05;
    memcpy(info.regist_key, key, strlen(key));
    for(int i = 0; i < 16; i++) {
        unsigned value;
        if(sscanf(morning + 2*i, "%2x", &value) != 1) return 2;
        info.morning[i] = value;
    }
    ChiakiSession session;
    if(chiaki_session_init(&session, &info, &log) != CHIAKI_ERR_SUCCESS) return 1;
    ChiakiCtrlDisplaySink display = {.cantdisplay_cb = cantdisplay_cb};
    chiaki_session_ctrl_set_display_sink(&session, &display);
    chiaki_session_set_event_cb(&session, event_cb, NULL);
    if(chiaki_session_start(&session) != CHIAKI_ERR_SUCCESS) {
        chiaki_session_fini(&session);
        return 1;
    }
    for(int i = 0; i < 250 && !connected && !quit_seen; i++) usleep(100000);
    char line[32];
    if(connected && !quit_seen) {
        puts("ready");
        fflush(stdout);
        while(!quit_seen && fgets(line, sizeof line, stdin)) {
            line[strcspn(line, "\r\n")] = 0;
            if(!strcmp(line, "stop")) break;
            ChiakiControllerState pad;
            chiaki_controller_state_set_idle(&pad);
            for(size_t i = 0; i < sizeof BUTTONS / sizeof BUTTONS[0]; i++)
                if(!strcmp(line, BUTTONS[i].name)) pad.buttons = BUTTONS[i].bit;
            if(!pad.buttons || chiaki_session_set_controller_state(&session, &pad)) break;
            usleep(150000);
            chiaki_controller_state_set_idle(&pad);
            if(chiaki_session_set_controller_state(&session, &pad) || quit_seen) break;
            puts("sent");
            fflush(stdout);
        }
    }
    chiaki_session_stop(&session);
    chiaki_session_join(&session);
    chiaki_session_fini(&session);
    return connected ? 0 : 1;
}
