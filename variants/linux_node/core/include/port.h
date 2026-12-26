/*
 * port.h: what one MeshCom node on Linux gets from the core. Plain C interface, used by every part.
 *
 * One node is one process. Everything a node owns hangs on three things set at start:
 *   its folder (--dir), its clock (--clock) and its seed (--seed). Nothing is global on the computer.
 *
 * Rules for every part (net, store, radio):
 *   - time only through port_now_us() / millis() / delay(), never the system clock;
 *   - randomness only through port_random_u32(), never rand() or /dev/urandom;
 *   - files only below port_dir() (net: also the PC's routes and name servers); ports and paths only from port_conf();
 *   - code runs only inside the node's tasks: exactly one task runs at a time and it is switched only
 *     where it waits (delay, queue, semaphore, yield). No own threads that call into the firmware.
 *     While a task sits in a system call (a name lookup, a socket) the whole node waits.
 *   - the core ignores SIGPIPE: a send or write to a side that is gone returns -1, a part sets no signal.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- instance ------------------------------------------------------------------------------- */
/* Reads --key=value arguments, then <dir>/node.conf (key=value lines; arguments win). Needs --dir. */
void port_init(int argc, char **argv);
const char *port_conf(const char *key, const char *dflt);
long port_conf_int(const char *key, long dflt);
void port_conf_known(const char *names);    /* a setting of no name in this list ends the start; serial# = serial<n> */
const char *port_dir(void);                 /* the node's folder, exists after port_init() */
void port_mac(uint8_t mac[6]);              /* the node's hardware address: made once, kept in <dir>/mac */
void port_restart(void);                    /* start the same program again, same arguments, clock at 0 */

/* ---- the one clock --------------------------------------------------------------------------- */
/* Microseconds since the node started, plus --clock_start_ms. --clock=real follows the PC; --clock=sim
 * is simulated time: it moves only when the node waits (and 1 us per reading). */
uint64_t port_now_us(void);
int port_clock_is_sim(void);
/* The same time without the cost of a reading, for the port's own waiting (a held console line): a
 * node that only waits leaves no trace in a simulated run. port_air_us() tells it in the air's clock
 * when the node has one (--clock=sim:unix:), else it is the same number. */
uint64_t port_peek_us(void);
uint64_t port_air_us(void);
/* Microseconds since 1970 as the node sees them: the PC's time (real) or --epoch + node time (sim),
 * plus what the firmware set with settimeofday(). */
int64_t port_wall_us(void);
void port_wall_set_us(int64_t wall_us);
/* Simulated time only: the coordinator (the simulated air). Called when the clock has to move, by a
 * wait of all tasks or a reading, from now_us to want_us; it returns the time the node may be at (>= now_us;
 * if earlier than want_us the node asks again from there). Without a coordinator simulated time runs freely.
 * --clock=sim:unix:<path> installs the WAIT/GO client of clock_client.cpp. */
typedef uint64_t (*port_grant_fn)(uint64_t now_us, uint64_t want_us, void *ctx);
void port_clock_set_grant(port_grant_fn fn, void *ctx);
void port_clock_radio_wrote(void);         /* the radio part calls it after each write to the radio socket */

/* ---- the one seed ---------------------------------------------------------------------------- */
uint32_t port_random_u32(void);
void port_random_bytes(void *buf, size_t len);

/* ---- tasks ------------------------------------------------------------------------------------ */
typedef struct PortTask PortTask;
typedef struct PortWait PortWait;           /* a place tasks wait at (semaphore, queue, ...) */
#define PORT_FOREVER UINT64_MAX

void port_sched_start(const char *main_task_name); /* the calling thread becomes the first task */
void port_alive(void);                      /* a long piece of work says it is alive (see --hang_s) */
PortTask *port_task_create(void (*fn)(void *), void *arg, const char *name, int priority);
void port_task_delete(PortTask *task);      /* NULL = the calling task (does not return) */
PortTask *port_task_self(void);
const char *port_task_name(PortTask *task);
int port_task_count(void);
void port_sleep_us(uint64_t us);            /* the calling task waits this long, others run */
void port_yield(void);                      /* ready tasks of the same or a higher priority run first */
PortWait *port_wait_new(void);
void port_wait_free(PortWait *w);
void port_wait(PortWait *w, uint64_t timeout_us);  /* until port_wake_one() or the time is over */
void port_wake_one(PortWait *w);

#ifdef __cplusplus
}
#endif
