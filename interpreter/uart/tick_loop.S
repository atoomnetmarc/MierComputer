/*
The UART tick loop: sends and receives 8N1 frames.

Copyright Marc Ketel
SPDX-License-Identifier: Apache-2.0
*/

// The tick loop sends and receives 8N1 frames, LSB first. Timer/Counter0
// overflows once per tick: each tick ends with TCNT0 minus TICK, so the
// tick length does not depend on the work in the tick. The loop ends when
// the transmitter and the receiver are idle. It continues at `jump`,
// because the SRAM write of a received byte ends the SRAM stream, and a
// start bit can end an EEPROM read (eeprom_abort).
//
// rx_ticks is 0 outside the loop and at the SRAM write.
st_uart_tx:
    mov tx_bits, temp1
    ldi tx_ticks, 10 * TICKS_PER_BIT // start, 8 data, stop
    sbi DDRB, TX // start bit
    sbis PINB, RX // the first tick is a tick away: test RX as a tick does
    ldi rx_ticks, FRAME_TICKS
    rjmp uart_start
uart_rx_start:
    clr tx_ticks
    ldi rx_ticks, FRAME_TICKS
uart_start:
    clr temp2
    out TCNT0, temp2
    // TCNT0 counts during in, subi and out, and the write drops the
    // counts after in: 2 (measured in simavr).
uart_reload:
    in temp2, TCNT0
    subi temp2, TICK - 2
    out TCNT0, temp2
    ldi temp2, _BV(TOV0)
    out TIFR, temp2 // clear TOV0
uart_wait:
    in temp2, TIFR
    sbrs temp2, TOV0
    rjmp uart_wait

    // Every TICKS_PER_BIT ticks the next TX bit: data, then 1 for the
    // stop bit.
    tst tx_ticks
    breq uart_rx_tick
    dec tx_ticks
    mov temp2, tx_ticks
    andi temp2, TICKS_PER_BIT - 1
    brne uart_rx_tick
    sbrs tx_bits, 0
    sbi DDRB, TX
    sbrc tx_bits, 0
    cbi DDRB, TX
    sec
    ror tx_bits

    // Idle: test for a start bit. Else sample at each bit centre, and
    // store the byte at the stop bit centre. tests/test_firmware.c finds
    // the global symbol: each tick handles RX here.
    .global uart_rx_tick
uart_rx_tick:
    tst rx_ticks
    brne uart_rx_bit
    sbis PINB, RX
    ldi rx_ticks, FRAME_TICKS
    rjmp uart_next
uart_rx_bit:
    dec rx_ticks
    breq uart_rx_done
    mov temp2, rx_ticks
    andi temp2, TICKS_PER_BIT - 1
    brne uart_next
    clc
    sbic PINB, RX
    sec
    ror rx_bits
    rjmp uart_next
uart_rx_done:
    cp rx_head, rx_tail
    brne uart_store
    sbrs uart_status, RX_AVAILABLE
    rjmp uart_store
    ori uart_status, _BV(RX_OVERRUN) // buffer full
    rjmp uart_next
uart_store:
    RING_ADDR rx_head
    rcall sram_write
    inc rx_head
    ori uart_status, _BV(RX_AVAILABLE)
uart_next:
    mov temp2, tx_ticks
    or temp2, rx_ticks
    brne uart_reload
    rjmp jump
