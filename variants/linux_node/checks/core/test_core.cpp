// A small Arduino program for port_core: tasks, a queue, a mutex, the clock and the seed leave a trace on
// stdout. test/run.sh runs it and compares traces.
#include <Arduino.h>
#include <dirent.h>
#include <fcntl.h>
#include <string>
#include <unistd.h>

static QueueHandle_t queue;
static SemaphoreHandle_t mutex;
static int shared = 0;

static void producer(void *) {
    for (int i = 1; i <= 5; i++) {
        vTaskDelay(pdMS_TO_TICKS(100 + random(50)));
        xQueueSend(queue, &i, portMAX_DELAY);
    }
    vTaskDelete(NULL);
}

static void worker(void *arg) {
    for (int i = 0; i < 3; i++) {
        xSemaphoreTake(mutex, portMAX_DELAY);
        int seen = shared;
        delay(30);  // another task must not get in while the mutex is held
        shared = seen + 1;
        xSemaphoreGive(mutex);
        delay(7);
    }
    Serial.printf("%lu worker %s done\n", millis(), (const char *)arg);
    vTaskDelete(NULL);
}

static int open_descriptors() {
    int n = 0;
    DIR *d = opendir("/proc/self/fd");
    while (readdir(d)) n++;
    closedir(d);
    return n - 3;  // without ".", ".." and the descriptor of this listing
}

// --restart=1: restart once, as ESP.restart() does. The second start must find the folder free again and
// must not have inherited the descriptor that the first start left open on purpose.
static void restart_check() {
    std::string mark = std::string(port_dir()) + "/restarted";
    if (access(mark.c_str(), F_OK) != 0) {
        close(open(mark.c_str(), O_CREAT | O_WRONLY, 0600));
        open("/dev/null", O_RDONLY);
        Serial.printf("descriptors before restart %d\n", open_descriptors());
        ESP.restart();
    }
    unlink(mark.c_str());
    Serial.printf("descriptors after restart %d\n", open_descriptors());
    Serial.flush();
    exit(0);
}

void setup() {
    Serial.begin(115200);
    if (port_conf_int("restart", 0)) restart_check();
    Serial1.begin(9600);  // a path only with --serial1=<path>
    Serial1.write('W');   // as the firmware asks its GPS module what it is
    uint8_t mac[6];
    port_mac(mac);
    Serial.printf("start mac %02x:%02x:%02x:%02x:%02x:%02x dir %s\n", mac[0], mac[1], mac[2], mac[3], mac[4],
                  mac[5], port_dir());
    queue = xQueueCreate(2, sizeof(int));
    mutex = xSemaphoreCreateMutex();
    xTaskCreate(producer, "producer", 4096, NULL, 2, NULL);
    xTaskCreatePinnedToCore(worker, "A", 4096, (void *)"A", 1, NULL, 0);
    xTaskCreatePinnedToCore(worker, "B", 4096, (void *)"B", 1, NULL, 1);
    String s = String("String ") + 42 + ' ' + String(3.5, 1);
    Serial.println(s);
    Serial.println(IPAddress(192, 168, 1, 7));
    struct tm noon = {};  // 2026-07-01 12:00:00, as the firmware turns its clock fields into seconds
    noon.tm_year = 126, noon.tm_mon = 6, noon.tm_mday = 1, noon.tm_hour = 12;
    Serial.printf("mktime %ld\n", (long)mktime(&noon));
}

void loop() {
    static int got = 0;
    int item;
    if (xQueueReceive(queue, &item, 0) == pdTRUE) {
        Serial.printf("%lu item %d random %ld time %ld\n", millis(), item, random(1000), (long)time(nullptr));
        got++;
        if (port_conf_int("wrote", 0)) port_clock_radio_wrote();  // as the radio part does after a send
    }
    int never;
    if (got == 5 && xQueueReceive(queue, &never, pdMS_TO_TICKS(250)) == pdFALSE) {
        unsigned long t0 = millis();
        while (millis() - t0 < 20) {}  // a busy wait on the clock must end
        Serial.printf("%lu shared %d busy-wait over\n", millis(), shared);
        Serial.flush();
        exit(shared == 6 ? 0 : 1);
    }
    if (Serial.available()) Serial.printf("%lu console %c\n", millis(), Serial.read());
    if (Serial1.available()) Serial.printf("serial1 %c\n", Serial1.read());
}
