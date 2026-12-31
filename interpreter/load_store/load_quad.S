/*
Reads a MierComputer register quad.

Copyright Marc Ketel
SPDX-License-Identifier: Apache-2.0
*/

// Loads the quad at Z as an address.
// Parameters: ZL the number of the first register of the quad.
// Returns: addr0 - addr2 bits 23-0, addr3 bits 31-24.
// Changes: ZL, to the number of the last register.
load_quad:
    ld addr0, Z
    inc ZL
    ld addr1, Z
    inc ZL
    ld addr2, Z
    inc ZL
    ld addr3, Z
    ret
