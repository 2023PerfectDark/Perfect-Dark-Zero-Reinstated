// Upstream 2.0 native-memory optimization, mapped to the verified TU3 XDK
// routines (TU0 uses different addresses). Preserve the SDK fallback for
// overlap, special address ranges and non-byte memset values.
#include <rex/kernel/crt/native_memory.h>

REX_NATIVE_MEMORY_HOOKS(sub_82AA8CC0, sub_82AA9310, sub_82AA77C0)
