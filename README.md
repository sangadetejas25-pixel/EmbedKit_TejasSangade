# EmbedKit — UART Frame Parser

*Author:* Tejas Sangade

A UART frame parser module in standard C (C99), built as a byte-by-byte
state machine. It validates frames of the form
SOF (0xAA) | CMD | LEN (0-16) | PAYLOAD | CHECKSUM, where the checksum
is the XOR of CMD, LEN and all payload bytes. It also handles inter-byte
timeout and checksum mismatch, resetting cleanly after either error.

## Build and run

    gcc -Wall -std=c99 uart_parser.c -o uart_parser
    ./uart_parser

## Tests

main() runs the four given tests: a clean valid frame, a mid-frame
timeout followed by a recovery frame, two valid frames back-to-back,
and the timeout case repeated with timeout disabled (ending in a
checksum error instead).
