#include "config_unify.h"

#if defined(NRF52833_XXAA) && (UNIFYING_USE_USB_SERIAL == 0)

// Definition of the no-op `Serial` object declared in serial_bridge.h.
// It exists only to satisfy the Adafruit BSP core's unconditional references
// to `Serial`. It does not touch any UART hardware; all real I/O uses RTT.
#include "serial_bridge.h"

UnifyingSerialStub Serial;

#endif
