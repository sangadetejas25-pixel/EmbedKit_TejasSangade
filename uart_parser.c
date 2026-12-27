#include <stdio.h>
#include <stdint.h>
#include <string.h>

#define SOF_BYTE        0xAA
#define MAX_PAYLOAD     16

#define PARSER_OK       1
#define PARSER_WAITING  0
#define PARSER_ERR_CRC  -1
#define PARSER_ERR_TIMEOUT -2
typedef enum {
    WAIT_SOF,
    GET_CMD,
    GET_LEN,
    GET_PAYLOAD,
    GET_CHECKSUM
} ParserState;

typedef struct {
    ParserState state;
    uint8_t cmd;
    uint8_t len;
    uint8_t payload[MAX_PAYLOAD];
    uint8_t index;
    uint8_t checksum;
    uint32_t last_time;
    uint32_t timeout;
} UartParser;
static void parser_reset(UartParser *p)
{
    p->state = WAIT_SOF;
    p->cmd = 0;
    p->len = 0;
    p->index = 0;
    p->checksum = 0;
}

static void parser_init(UartParser *p, uint32_t timeout)
{
    memset(p, 0, sizeof(UartParser));
    p->timeout = timeout;
    parser_reset(p);
}
static int parser_feed(UartParser *p, uint8_t byte, uint32_t now)
{
    if (p->state != WAIT_SOF &&
    p->timeout !=0 &&
    (now - p->last_time) > p->timeout) {
    parser_reset(p);
    return PARSER_ERR_TIMEOUT;
   }

    switch (p->state) {
    case WAIT_SOF:
        if (byte == SOF_BYTE) {
            p->state = GET_CMD;
            }
        break;
    case GET_CMD:
       p->cmd = byte;
       p->checksum = byte;
       p->state = GET_LEN;
        break;
    case GET_LEN:
       if (byte > MAX_PAYLOAD) {
          parser_reset(p);
          break;
         }
        p->len = byte;
        p->checksum ^= byte;
        p->index = 0;
        p->state = (p->len == 0) ? GET_CHECKSUM : GET_PAYLOAD;
        break;
    case GET_PAYLOAD:
        p->payload[p->index] = byte;
        p->index++;
        p->checksum ^= byte;
        if (p->index >= p->len) {
          p->state = GET_CHECKSUM;
         }
        break;
    case GET_CHECKSUM:
        p->last_time = now;
       if (byte == p->checksum) {
       p->state = WAIT_SOF;
       return PARSER_OK;
      }
      parser_reset(p);
      return PARSER_ERR_CRC;
        break;
    }

    p->last_time = now;
    return PARSER_WAITING;
}
static void feed_bytes(UartParser *p, const uint8_t *bytes,
                       const uint32_t *times, int count)
{
    int i;
    for (i = 0; i < count; i++) {
        uint32_t prev_time = p->last_time;
        int result = parser_feed(p, bytes[i], times[i]);

        if (result == PARSER_ERR_TIMEOUT) {
    printf("t=%ums byte=0x%02X -> TIMEOUT (%ums gap > %ums) -- parser reset\n",
           (unsigned int)times[i], bytes[i],
           (unsigned int)(times[i] - prev_time),
           (unsigned int)p->timeout);
    result = parser_feed(p, bytes[i], times[i]);
    printf("t=%ums byte=0x%02X -> receiving... (re-fed after reset)\n",
           (unsigned int)times[i], bytes[i]);
} else if (result == PARSER_OK) {
    int j;
    printf("t=%ums byte=0x%02X -> FRAME OK CMD=0x%02X LEN=%u PAYLOAD=[",
           (unsigned int)times[i], bytes[i], p->cmd,
           (unsigned int)p->len);
    for (j = 0; j < p->len; j++) {
        printf("%02X%s", p->payload[j],
               (j + 1 < p->len) ? " " : "");
    }
    printf("]\n");
} else if (result == PARSER_ERR_CRC) {
    printf("t=%ums byte=0x%02X -> CHECKSUM ERROR -- parser reset\n",
           (unsigned int)times[i], bytes[i]);
} else {
    printf("t=%ums byte=0x%02X -> receiving...\n",
           (unsigned int)times[i], bytes[i]);
}
    }
}
int main(void)
{
    UartParser parser;

    /* Test 1 -- Clean Valid Frame */
    {
        uint8_t bytes[] = {0xAA, 0x01, 0x03, 0x10, 0x20, 0x30, 0x22};
        uint32_t times[] = {0, 5, 10, 15, 20, 25, 30};
        printf("Test 1 -- Clean Valid Frame\n");
        parser_init(&parser, 50);
        feed_bytes(&parser, bytes, times,
                   (int)(sizeof(bytes) / sizeof(bytes[0])));
        printf("\n");
    }

    /* Test 2 -- Timeout Mid-Frame, Then Recovery */
    {
        uint8_t bytes[] = {0xAA, 0x01, 0x03, 0x10,
                           0xAA, 0x05, 0x01, 0x7F, 0x7B};
        uint32_t times[] = {0, 5, 10, 15, 200, 205, 210, 215, 220};
        printf("Test 2 -- Timeout Mid-Frame, Then Recovery\n");
        parser_init(&parser, 50);
        feed_bytes(&parser, bytes, times,
                   (int)(sizeof(bytes) / sizeof(bytes[0])));
        printf("\n");
    }
     /* Test 3 -- Two Valid Frames Back-to-Back */
    {
        uint8_t bytes[] = {0xAA, 0x03, 0x01, 0x55, 0x57,
                           0xAA, 0x04, 0x02, 0xAA, 0xBB, 0x17};
        uint32_t times[] = {0, 5, 10, 15, 20, 25, 30, 35, 40, 45, 50};
        printf("Test 3 -- Two Valid Frames Back-to-Back\n");
        parser_init(&parser, 50);
        feed_bytes(&parser, bytes, times,
                   (int)(sizeof(bytes) / sizeof(bytes[0])));
        printf("\n");
    }

    /* Test 4 -- Timeout Disabled */
    {
        uint8_t bytes[] = {0xAA, 0x01, 0x03, 0x10,
                           0xAA, 0x05, 0x01, 0x7F, 0x7B};
        uint32_t times[] = {0, 5, 10, 15, 200, 205, 210, 215, 220};
        printf("Test 4 -- Timeout Disabled (timeout = 0)\n");
        parser_init(&parser, 0);
        feed_bytes(&parser, bytes, times,
                   (int)(sizeof(bytes) / sizeof(bytes[0])));
        printf("Different from Test 2: no timeout fires, "
               "so the frame fails checksum instead.\n");
    }
    return 0;
}