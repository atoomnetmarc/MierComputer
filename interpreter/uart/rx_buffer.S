/*
UART_RX: reads the byte at the tail of the receive ring buffer into
r[rd]. With an empty buffer, UART_RX branches with offset 0 to itself.

Copyright Marc Ketel
SPDX-License-Identifier: Apache-2.0
*/

ld_uart_rx:
    sbrc uart_status, RX_AVAILABLE
    rjmp ld_uart_rx_byte
    clr byte1
    rjmp branch
ld_uart_rx_byte:
    RING_ADDR rx_tail
    rcall sram_read
    st Z, temp1
    inc rx_tail
    clr uart_status // overrun cleared
    cpse rx_head, rx_tail
    ldi uart_status, _BV(RX_AVAILABLE)
    rjmp resume
