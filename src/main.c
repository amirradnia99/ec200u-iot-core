/**
 * ==============================================================================
 * 📡 EC200U-IOT-CORE (VERSION 1.0.0)
 * ==============================================================================
 * Target Module : Quectel EC200U-EU
 * Platform      : Windows (Win32 Serial API)
 *
 * Description:
 * Core modem driver implementing a deterministic Finite State Machine (FSM) 
 * for AT command orchestration and URC parsing.
 *
 * Status: Initial Release (Development)
 * - Fixed "Missing Command" bug using cmd_sent logic.
 * - Non-blocking ring buffer for serial I/O.
 * ==============================================================================
 */

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <math.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdarg.h>

/* --- CONFIGURATION --- */
#define SERIAL_PORT     "\\\\.\\COM22"
#define BAUDRATE        115200
#define RING_BUF_SIZE   32768
#define LINE_BUF_SIZE   4096

/* --- SYSTEM STATE --- */
typedef enum {
    SM_HW_INIT,
    SM_PWR_CHECK,
    SM_PWR_PULSE,
    SM_WAIT_RDY,
    SM_CONFIG_SYS,
    SM_IDLE,
    SM_SIMULATE_DATA,
    SM_RECOVERY
} SystemState;

typedef struct {
    HANDLE hSerial;
    SystemState state;
    DWORD state_entry_ms;
    bool cmd_sent; 
    uint8_t ring[RING_BUF_SIZE];
    uint32_t head;
    uint32_t tail;
    char line_buf[LINE_BUF_SIZE];
    uint32_t line_idx;
    bool mail_ok;
    bool mail_error;
    bool mail_rdy;
    int rssi;
    char gps_lat[16];
    char gps_lon[16];
} SystemContext;

static SystemContext ctx;

/* --- LOGGING --- */
static void logger(const char *tag, const char *fmt, ...) {
    char msg[1024];
    va_list args;
    va_start(args, fmt);
    vsnprintf(msg, sizeof(msg), fmt, args);
    va_end(args);
    SYSTEMTIME st;
    GetLocalTime(&st);
    printf("[%02d:%02d:%02d.%03d] [%s] %s\n", 
           st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, tag, msg);
}

/* --- SERIAL HAL --- */
static void rb_push(uint8_t byte) {
    uint32_t next = (ctx.head + 1) % RING_BUF_SIZE;
    if (next != ctx.tail) { ctx.ring[ctx.head] = byte; ctx.head = next; }
}

static bool rb_pop(uint8_t *byte) {
    if (ctx.head == ctx.tail) return false;
    *byte = ctx.ring[ctx.tail];
    ctx.tail = (ctx.tail + 1) % RING_BUF_SIZE;
    return true;
}

static void hal_send(const char *cmd) {
    char buf[LINE_BUF_SIZE];
    DWORD written = 0;
    snprintf(buf, sizeof(buf), "%s\r\n", cmd);
    if (!WriteFile(ctx.hSerial, buf, (DWORD)strlen(buf), &written, NULL)) {
        logger("ERR", "Serial write failed");
        return;
    }
    logger("TX", "%s", cmd);
    ctx.mail_ok = false;
    ctx.mail_error = false;
}

static void parse_urc(char *line) {
    while (*line <= 32 && *line) line++;
    if (strlen(line) < 2) return;
    logger("RX", "%s", line);
    if (strcmp(line, "OK") == 0) ctx.mail_ok = true;
    else if (strstr(line, "ERROR")) ctx.mail_error = true;
    else if (strstr(line, "RDY")) ctx.mail_rdy = true;
}

static void hal_poll(void) {
    uint8_t buf[256];
    DWORD bytes = 0;
    if (ReadFile(ctx.hSerial, buf, sizeof(buf), &bytes, NULL) && bytes) {
        for (DWORD i = 0; i < bytes; i++) rb_push(buf[i]);
    }
    uint8_t c;
    int limit = 128;
    while (limit-- && rb_pop(&c)) {
        if (c == '\n' || c == '\r') {
            if (ctx.line_idx > 0) {
                ctx.line_buf[ctx.line_idx] = 0;
                parse_urc(ctx.line_buf);
                ctx.line_idx = 0;
            }
        } else if (ctx.line_idx < LINE_BUF_SIZE - 1) {
            ctx.line_buf[ctx.line_idx++] = (char)c;
        }
    }
}

/* --- FSM LOGIC --- */
static void state_set(SystemState next) {
    ctx.state = next;
    ctx.state_entry_ms = GetTickCount();
    ctx.cmd_sent = false;
    ctx.mail_ok = false;
    ctx.mail_error = false;
}

static void fsm_run(void) {
    DWORD elapsed = GetTickCount() - ctx.state_entry_ms;
    switch (ctx.state) {
        case SM_HW_INIT:
            state_set(SM_PWR_CHECK);
            break;
        case SM_PWR_CHECK:
            if (!ctx.cmd_sent) { hal_send("AT"); ctx.cmd_sent = true; }
            if (ctx.mail_ok) { logger("SYS", "Modem online"); state_set(SM_CONFIG_SYS); }
            else if (elapsed > 1500) { logger("SYS", "Retrying..."); state_set(SM_PWR_CHECK); }
            break;
        case SM_CONFIG_SYS:
            if (!ctx.cmd_sent) { hal_send("ATE0"); ctx.cmd_sent = true; }
            if (ctx.mail_ok) { hal_send("AT+CMEE=2"); state_set(SM_IDLE); }
            break;
        case SM_IDLE:
            if (elapsed > 3000) state_set(SM_SIMULATE_DATA);
            break;
        case SM_SIMULATE_DATA:
            if (!ctx.cmd_sent) {
                ctx.rssi = 99;
                strcpy(ctx.gps_lat, "0.0000");
                strcpy(ctx.gps_lon, "0.0000");
                logger("SIM", "{\"rssi\":%d,\"gps\":[%s,%s]}", ctx.rssi, ctx.gps_lat, ctx.gps_lon);
                ctx.cmd_sent = true;
            }
            if (elapsed > 100) state_set(SM_IDLE);
            break;
        default:
            state_set(SM_HW_INIT);
            break;
    }
}

int main(void) {
    ctx.hSerial = CreateFileA(SERIAL_PORT, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (ctx.hSerial == INVALID_HANDLE_VALUE) { return 1; }
    DCB dcb = {0}; dcb.DCBlength = sizeof(dcb); GetCommState(ctx.hSerial, &dcb);
    dcb.BaudRate = BAUDRATE; dcb.ByteSize = 8; dcb.Parity = NOPARITY; dcb.StopBits = ONESTOPBIT;
    dcb.fRtsControl = RTS_CONTROL_ENABLE; dcb.fDtrControl = DTR_CONTROL_ENABLE;
    SetCommState(ctx.hSerial, &dcb);
    COMMTIMEOUTS t = {50, 0, 50, 0, 50}; SetCommTimeouts(ctx.hSerial, &t);

    logger("SYS", "Booting EC200U-IOT-CORE (V1.0.0)");
    state_set(SM_HW_INIT);
    while (1) { hal_poll(); fsm_run(); Sleep(10); }
    return 0;
}