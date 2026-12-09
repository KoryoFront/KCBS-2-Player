/* Windows compile-time compatibility for the Dream sources.
   Dream expects the POSIX byte-order helpers (ntohs/htonl/ntohl/htons) that
   Winsock supplies. Some Dream headers pull in <windows.h> first, which with
   WIN32_LEAN_AND_MEAN hides those, so define portable equivalents. */
#pragma once
#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <winsock2.h>
#  ifndef ntohs
static inline unsigned short kcbs_ntohs(unsigned short v) { return (unsigned short)((v >> 8) | (v << 8)); }
static inline unsigned long  kcbs_ntohl(unsigned long v) {
    return ((v & 0x000000FFu) << 24) | ((v & 0x0000FF00u) << 8) |
           ((v & 0x00FF0000u) >> 8)  | ((v & 0xFF000000u) >> 24);
}
#    define ntohs kcbs_ntohs
#    define htons kcbs_ntohs
#    define ntohl kcbs_ntohl
#    define htonl kcbs_ntohl
#  endif
#endif
