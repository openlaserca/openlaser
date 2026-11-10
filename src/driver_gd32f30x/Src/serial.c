/*

  serial.c - serial port implementation for STM32F3xx ARM processors

  Part of grblHAL

  Copyright (c) 2019-2025 Terje Io

  grblHAL is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.

  grblHAL is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
  GNU General Public License for more details.

  You should have received a copy of the GNU General Public License
  along with grblHAL. If not, see <http://www.gnu.org/licenses/>.

*/

#include <string.h>
#include "serial.h"
#include "hal.h"
#include "protocol.h"
#include "main.h"
#if USB_SERIAL_CDC
#include "usb_serial.h"
#endif
#define USART_IRQHandler USART0_IRQHandler

/* settings for used USART (UASRT0) and pins, TX = PA9, RX = PA10 */
#define RCU_GPIO            RCU_GPIOA
#define RCU_UART            RCU_USART0
#define USART               USART0
#define UART_TX_RX_GPIO     GPIOA
#define UART_TX_GPIO_PIN    GPIO_PIN_9
#define UART_RX_GPIO_PIN    GPIO_PIN_10
#define USART_IRQn          USART0_IRQn

static stream_rx_buffer_t rxbuf = {0};
static stream_tx_buffer_t txbuf = {0};
// OpenLaser diagnostics: bytes queued by serialPutC and bytes written to the
// UART by the TX interrupt (read over SWD to locate byte loss).
volatile uint32_t ol_tx_queued = 0, ol_tx_sent = 0, ol_rx_bytes = 0, ol_rx_errors = 0;
static enqueue_realtime_command_ptr enqueue_realtime_command = protocol_enqueue_realtime_command;

/*static*/ io_stream_properties_t serial[] = {
    {
      .type = StreamType_Serial,
      .instance = 0,
      .flags.claimable = On,
      .flags.claimed = Off,
      .flags.can_set_baud = Off,
      .claim = serialInit
    }
#if USB_SERIAL_CDC
    ,
    {
        .type = StreamType_Serial,
        .instance = 1,
        .flags.claimable = On,
        .flags.claimed = Off,
        .flags.can_set_baud = Off,
        .claim = usbInit
    }
#endif
};

void serialRegisterStreams (void)
{
    static io_stream_details_t streams = {
        .n_streams = sizeof(serial) / sizeof(io_stream_properties_t),
        .streams = serial,
    };

    static const periph_pin_t tx0 = {
        .function = Output_TX,
        .group = PinGroup_UART1,
        .port  = (void *)UART_TX_RX_GPIO,
        .pin   = 9,
        .mode  = { .mask = PINMODE_OUTPUT },
        .description = "UART1"
    };

    static const periph_pin_t rx0 = {
        .function = Input_RX,
        .group = PinGroup_UART1,
        .port  = (void *)UART_TX_RX_GPIO,
        .pin   = 10,
        .mode  = { .mask = PINMODE_NONE },
        .description = "UART1"
    };

#if USB_SERIAL_CDC
    static const periph_pin_t usbdm = {
        .function = Virtual_Pin,
        .group = PinGroup_USB,
        .port  = (void *)GPIOA,
        .pin   = 11,
        .mode  = { .mask = PINMODE_NONE },
        .description = "USB_DM"
    };
    
    static const periph_pin_t usbdp = {
        .function = Virtual_Pin,
        .group = PinGroup_USB,
        .port  = (void *)GPIOA,
        .pin   = 12,
        .mode  = { .mask = PINMODE_NONE },
        .description = "USB_DP"
    };

    hal.periph_port.register_pin(&usbdp);
    hal.periph_port.register_pin(&usbdm);

#endif

    hal.periph_port.register_pin(&rx0);
    hal.periph_port.register_pin(&tx0);

    stream_register_streams(&streams);
}

//
// Returns number of free characters in serial input buffer
//
static uint16_t serialRxFree (void)
{
    uint16_t tail = rxbuf.tail, head = rxbuf.head;

    return RX_BUFFER_SIZE - BUFCOUNT(head, tail, RX_BUFFER_SIZE);
}

//
// Flushes the serial input buffer
//
static void serialRxFlush (void)
{
    rxbuf.tail = rxbuf.head;
}

//
// Flushes and adds a CAN character to the serial input buffer
//
static void serialRxCancel (void)
{
    rxbuf.data[rxbuf.head] = ASCII_CAN;
    rxbuf.tail = rxbuf.head;
    rxbuf.head = BUFNEXT(rxbuf.head, rxbuf);
}

//
// Writes a character to the serial output stream
//
static bool serialPutC (const uint8_t c)
{
    uint16_t next_head = BUFNEXT(txbuf.head, txbuf);    // Get pointer to next free slot in buffer

    while(txbuf.tail == next_head) {                    // While TX buffer full
        if(!hal.stream_blocking_callback())             // check if blocking for space,
            return false;                               // exit if not (leaves TX buffer in an inconsistent state)
    }

    txbuf.data[txbuf.head] = c;                         // Add data to buffer,
    // OpenLaser: barrier. Without it GCC stored head BEFORE the character (data[]
    // is not volatile), so the TX interrupt could send a stale byte: measured
    // ~4 corrupted "ok" replies per 10k-20k lines at 921600 ("o", "k", "kk").
    __DMB();
    txbuf.head = next_head;                             // update head pointer,
    ol_tx_queued++;                                     // count it (diagnostics) and
    usart_interrupt_enable(USART,USART_INT_TBE);        // enable TX interrupts
    return true;
}

//
// Writes a null terminated string to the serial output stream, blocks if buffer full
//
static void serialWriteS (const char *s)
{
    char c, *ptr = (char *)s;
    while((c = *ptr++) != '\0')
        serialPutC(c);
}

//
// serialGetC - returns -1 if no data available
//
static int32_t serialGetC (void)
{
    uint_fast16_t tail = rxbuf.tail;            // Get buffer pointer

    if(tail == rxbuf.head)
        return -1; // no data available

    __DMB();                                    // OpenLaser: read data only after seeing head
    int32_t data = (int32_t)rxbuf.data[tail];   // Get next character
    __DMB();                                    // OpenLaser: consume data before freeing the slot
    rxbuf.tail = BUFNEXT(tail, rxbuf);          // and update pointer

    return data;
}

static bool serialSuspendInput (bool suspend)
{
    return stream_rx_suspend(&rxbuf, suspend);
}

static bool serialEnqueueRtCommand (uint8_t c)
{
    return enqueue_realtime_command(c);
}

static enqueue_realtime_command_ptr serialSetRtHandler (enqueue_realtime_command_ptr handler)
{
    enqueue_realtime_command_ptr prev = enqueue_realtime_command;

    if(handler)
        enqueue_realtime_command = handler;

    return prev;
}

const io_stream_t *serialInit (uint32_t baud_rate)
{
    static const io_stream_t stream = {
        .type = StreamType_Serial,
        .is_connected = stream_connected,
        .read = serialGetC,
        .write = serialWriteS,
        .write_char = serialPutC,
        .enqueue_rt_command = serialEnqueueRtCommand,
        .get_rx_buffer_free = serialRxFree,
        .reset_read_buffer = serialRxFlush,
        .cancel_read_buffer = serialRxCancel,
        .suspend_read = serialSuspendInput,
        .set_enqueue_rt_handler = serialSetRtHandler
    };

    // OpenLaser: open at the requested rate (DRIVER_SERIAL_BAUD, driver.h) instead of
    // rejecting anything but grblHAL's fixed BAUD_RATE (115200).
    if(serial[0].flags.claimed || baud_rate == 0)
        return NULL;

    serial[0].flags.claimed = On;

    /* RCU Config*/
    rcu_periph_clock_enable(RCU_GPIO);
    rcu_periph_clock_enable (RCU_UART); // Make usart0 peripheral clock on

    /* connect port to USARTx_Tx and USARTx_Rx  */
    gpio_init(UART_TX_RX_GPIO, GPIO_MODE_AF_PP, GPIO_OSPEED_50MHZ, UART_TX_GPIO_PIN);
    gpio_init(UART_TX_RX_GPIO, GPIO_MODE_IN_FLOATING, GPIO_OSPEED_50MHZ, UART_RX_GPIO_PIN);

    /* USART configure <baud_rate> 8N1 */
    usart_deinit(USART);
    usart_word_length_set(USART, USART_WL_8BIT);
    usart_stop_bit_set(USART, USART_STB_1BIT);
    usart_parity_config(USART, USART_PM_NONE);
    usart_baudrate_set(USART, baud_rate);
    usart_hardware_flow_rts_config(USART, USART_RTS_DISABLE);  // Hardware flow control RTS
    usart_hardware_flow_cts_config(USART, USART_CTS_DISABLE);  // Hardware flow control CTS
    usart_receive_config(USART, USART_RECEIVE_ENABLE);
    usart_transmit_config(USART, USART_TRANSMIT_ENABLE);
    usart_enable(USART);
    nvic_irq_enable(USART_IRQn, 1, 0);
    usart_interrupt_enable(USART, USART_INT_RBNE);
    return &stream;
}

void USART_IRQHandler (void)
{
    if(RESET != usart_interrupt_flag_get(USART, USART_INT_FLAG_RBNE)) {
        // OpenLaser diagnostics: count received bytes and UART receive errors
        // (overrun / noise / framing), read before the data register.
        if(USART_STAT0(USART) & (USART_STAT0_ORERR | USART_STAT0_NERR | USART_STAT0_FERR))
            ol_rx_errors++;
        char data = usart_data_receive(USART);
        ol_rx_bytes++;
        if(!enqueue_realtime_command(data)) {                   // Check and strip realtime commands...
            uint16_t next_head = BUFNEXT(rxbuf.head, rxbuf);    // Get and increment buffer pointer
            if(next_head == rxbuf.tail)                         // If buffer full
                rxbuf.overflow = 1;                             // flag overflow
            else {
                rxbuf.data[rxbuf.head] = data;                  // if not add data to buffer
                rxbuf.head = next_head;                         // and update pointer
            }
        }
    }

    if((RESET != usart_interrupt_flag_get(USART, USART_INT_FLAG_TBE)) && (RESET !=usart_flag_get(USART, USART_FLAG_TBE)))  {
        uint_fast16_t tail = txbuf.tail;                    // Get buffer pointer
        usart_data_transmit(USART, txbuf.data[tail]);       // Send next character
        ol_tx_sent++;
        txbuf.tail = tail = BUFNEXT(tail, txbuf);           // and increment pointer
        if(tail == txbuf.head)                              // If buffer empty then
            usart_interrupt_disable(USART,USART_INT_TBE);   // disable UART TX interrupt
   }
}
