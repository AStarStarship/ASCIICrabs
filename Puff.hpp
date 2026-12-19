// Copyright AStarship <https://astarship.net>.
#pragma once
#ifndef _CrabsPuffHPP
#define _CrabsPuffHPP
#include "Puff.h"
#include "ROut.h"
#include "Ryu.hpp"  //< TRyuF2S/TRyuD2S shortest round-trip float print.
#if _Seam >= _CrabsIToS
#include "Binary.hpp"
#if _Seam == _CrabsIToS
namespace _ {
template<typename CHS = CHR>
CHS* TPrintPrinted(CHS* start = _NilP) {
  static CHS* buffer_begin = 0;
  if (start) {
    buffer_begin = start;
    return start;
  }
  RefOut() << "\n    Printed \"";
  CHS* string = buffer_begin;
  if (IsError(string)) 
    return string;
  CHS c = *string++;
  while (c) {
    RefOut() << CHA(c);
    c = *string++;
  }
  RefOut() << '\"';
  return string;
}

}  //< namespace _

#define BEGIN_ITOS_ALGORITHM                               \
  auto String_length = STRLength(value);                   \
  TPrintPrinted<CHS>(cursor);                              \
  for (ISN i = 0; i < String_length; ++i) cursor[i] = 'x'; \
  cursor[String_length] = 0;                               \
  RefOut() << "Expecting:" << value << " length:" << String_length
#define D_PRINT_PRINTED TPrintPrinted<CHS>()

#else
#define _DROut(item)
#define BEGIN_ITOS_ALGORITHM
#define D_PRINT_PRINTED
#endif

namespace _ {
/* Prints two chars to the console.
@warning This function DOES NOT do any error checking! */
template<typename CHS = CHR>
inline CHS* TSPrintNil(CHS* start) {
  *start = 0;
  return start;
}

/* Prints a single decimal to the socket.
@warning This function DOES NOT do any error checking!  */
template<typename CHS = CHR>
inline CHS* TSPrintDecimal(CHS* cursor, CHS value) {
  *TRef<CHS>(cursor) = '0' + value;
  D_PRINT_PRINTED;
  return cursor;
}

/* Prints a single decimal to the socket.
@warning This function DOES NOT do any error checking! */
template<typename CHS = CHR>
inline CHS* TSPrintChar(CHS* cursor, CHS value) {
  *cursor++ = value;
  D_PRINT_PRINTED;
  return cursor;
}

/* Utility function for printing a char with any Unicode conversion. */
inline CHA* Write(CHA* cursor, CHA c) { return TSPrintChar<CHA>(cursor, c); }

inline CHB* Write(CHB* cursor, CHB c) { return TSPrintChar<CHB>(cursor, c); }

inline CHC* Write(CHC* cursor, CHC c) { return TSPrintChar<CHC>(cursor, c); }

/* Prints a two decimals to the socket.
If the _Seam == _0_0_0 (1), then this function will utf debug data.
@warning This function DOES NOT do any error checking! */
template<typename CHS = CHR>
inline CHS* TSPrint2Decimals(CHS* socket, IUB decimal_pair) {
  // The LUT packs its first character into the native first byte. Write
  // code units, not an IUB through a possibly unaligned packed-text cursor.
#if _CPUEndian == _CPUEndianLittle
  socket[0] = CHS(IUA(decimal_pair));
  socket[1] = CHS(decimal_pair >> 8);
#else
  socket[0] = CHS(decimal_pair >> 8);
  socket[1] = CHS(IUA(decimal_pair));
#endif
  D_PRINT_PRINTED;
  return socket;
}

inline void SPrintCharPair(CHA* socket, IUB value) {
  TSPrint2Decimals<CHA>(socket, value);
}

inline void SPrintCharPair(CHB* cursor, IUB decimal_pair) {
  TSPrint2Decimals<CHB>(cursor, decimal_pair);
}

inline void SPrintCharPair(CHC* cursor, IUB decimal_pair) {
  TSPrint2Decimals<CHC>(cursor, decimal_pair);
}

/* Prints 8 decimals to the given socket with given LUT.*/
template<typename CHS = CHR>
CHS* TSPrint8Decimals(CHS* cursor, IUC value, const IUB* lut) {
  _DROut("\n    Printing 8 decimals:");
  _DROut(value);
  // Widen to 32-bit: with IUB (uint16_t) intermediates GCC emits
  // `shr dx,2` + `movzx edx,dx` partial-register sequences that cost a merge
  // stall per step and made this core 3.3x slower than the same maths in IUC.
  IUC pow_10_ui2 = 10000, digits6and5 = value / pow_10_ui2,
    digits2and1 = value - pow_10_ui2 * digits6and5;
  pow_10_ui2 = 100;
  IUC digits8and7 = digits6and5 / pow_10_ui2,
    digits4and3 = digits2and1 / pow_10_ui2;
  digits6and5 -= pow_10_ui2 * digits8and7;
  digits2and1 -= pow_10_ui2 * digits4and3;
  SPrintCharPair(cursor, lut[digits8and7]);
  auto increment = 2;
  cursor += increment;
  SPrintCharPair(cursor, lut[digits6and5]);
  cursor += increment;
  SPrintCharPair(cursor, lut[digits4and3]);
  cursor += increment;
  SPrintCharPair(cursor, lut[digits2and1]);
  D_PRINT_PRINTED;
  return cursor + increment;
}

inline IUC ToIUC(IUC value) { return value; }
inline IUC ToIUC(IUD value) { return IUC(value); }

/* Gets the greatest number of characters, digits and the nil, an IU can print.
A caller that can spare this many characters gets the branch-free fast path. */
template<typename IU>
constexpr ISN TUIntCharsMax() {
  return sizeof(IU) == 1   ? 4
         : sizeof(IU) == 2 ? 6
         : sizeof(IU) == 4 ? 11
                           : 21;
}

/* Keeps the undersized-socket path out of line so that the stack buffer it
needs cannot force a stack canary and frame setup onto the fast path. */
#if defined(USING_GCC)
#define _PuffNoInline __attribute__((noinline, cold))
#elif defined(USING_VISUAL_CPP_X64)
#define _PuffNoInline __declspec(noinline)
#else
#define _PuffNoInline
#endif

/* Prints four decimals from the four-digit LUT.
@warning This function DOES NOT do any error checking! */
template<typename CHS = CHR>
inline CHS* TSPrint4Decimals(CHS* cursor, IUC value, const IUC* lut) {
  // The LUT packs its first character into the native first byte, so write
  // code units instead of an IUC through a possibly unaligned cursor.
  IUC quad = lut[value];
#if _CPUEndian == _CPUEndianLittle
  cursor[0] = CHS(IUA(quad));
  cursor[1] = CHS(quad >> 8);
  cursor[2] = CHS(quad >> 16);
  cursor[3] = CHS(quad >> 24);
#else
  cursor[0] = CHS(quad >> 24);
  cursor[1] = CHS(quad >> 16);
  cursor[2] = CHS(quad >> 8);
  cursor[3] = CHS(IUA(quad));
#endif
  return cursor + 4;
}

/* Prints exactly eight zero-padded decimals with two four-digit lookups.
@warning This function DOES NOT do any error checking! */
template<typename CHS = CHR>
inline CHS* TSPrint8Decimals4(CHS* cursor, IUC value, const IUC* lut) {
  IUC digits8to5 = value / 10000, digits4to1 = value - 10000 * digits8to5;
  TSPrint4Decimals<CHS>(cursor, digits8to5, lut);
  return TSPrint4Decimals<CHS>(cursor + 4, digits4to1, lut);
}

/* Prints one to eight digits of a value below 10^8.
@return The address past the last digit written.
@warning This function DOES NOT do any error checking! */
template<typename CHS = CHR>
inline CHS* TSPrintUpTo8Digits(CHS* cursor, IUC value, const IUB* lut) {
  if (value < 10) {
    *cursor = CHS('0' + value);
    return cursor + 1;
  }
  if (value < 100) {
    SPrintCharPair(cursor, lut[value]);
    return cursor + 2;
  }
  if ((value >> 10) == 0) {  //< [100, 1023]
    if (value >= 1000) {     //< [1000, 1023]
      SPrintCharPair(cursor, lut[10]);
      SPrintCharPair(cursor + 2, lut[value - 1000]);
      return cursor + 4;
    }
    IUC msd = value / 100;
    *cursor = CHS('0' + msd);
    SPrintCharPair(cursor + 1, lut[value - msd * 100]);
    return cursor + 3;
  }
  if ((value >> 14) == 0) {  //< [1024, 16383]
    if (value >= 10000) {    //< [10000, 16383]
      *cursor++ = '1';
      value -= 10000;
    }
    IUC msd = value / 100;
    SPrintCharPair(cursor, lut[msd]);
    SPrintCharPair(cursor + 2, lut[value - msd * 100]);
    return cursor + 4;
  }
  if ((value >> 17) == 0) {  //< [16384, 131071]
    if (value >= 100000) goto Print6Digits;
    IUC msd = value / 10000, lsd = value - msd * 10000, mid = lsd / 100;
    *cursor = CHS('0' + msd);
    SPrintCharPair(cursor + 1, lut[mid]);
    SPrintCharPair(cursor + 3, lut[lsd - mid * 100]);
    return cursor + 5;
  }
  if ((value >> 20) == 0) {  //< [131072, 1048575]
  Print6Digits:              //< [0, 999999] plus the leading digit above
    if (value >= 1000000) {  //< [1000000, 1048575]
      *cursor++ = '1';
      value -= 1000000;
    }
    IUC msd = value / 10000, lsd = value - msd * 10000, mid = lsd / 100;
    SPrintCharPair(cursor, lut[msd]);
    SPrintCharPair(cursor + 2, lut[mid]);
    SPrintCharPair(cursor + 4, lut[lsd - mid * 100]);
    return cursor + 6;
  }
  if (value >= 10000000) return TSPrint8Decimals<CHS>(cursor, value, lut);
  IUC digits7and6 = value / 10000, digits5to1 = value - digits7and6 * 10000,
      digit7 = digits7and6 / 100, digits6and5 = digits7and6 - digit7 * 100,
      digits4and3 = digits5to1 / 100;
  *cursor = CHS('0' + digit7);
  SPrintCharPair(cursor + 1, lut[digits6and5]);
  SPrintCharPair(cursor + 3, lut[digits4and3]);
  SPrintCharPair(cursor + 5, lut[digits5to1 - digits4and3 * 100]);
  return cursor + 7;
}

/* Prints one to eight digits of a value below 10^8 with the four-digit LUT.
@return The address past the last digit written.
@warning This function DOES NOT do any error checking! */
template<typename CHS = CHR>
inline CHS* TSPrintUpTo8Digits4(CHS* cursor, IUC value, const IUB* lut,
  const IUC* lut4) {
  if (value < 10) {
    *cursor = CHS('0' + value);
    return cursor + 1;
  }
  if (value < 100) {
    SPrintCharPair(cursor, lut[value]);
    return cursor + 2;
  }
  if (value < 1000) {
    IUC msd = value / 100;
    *cursor = CHS('0' + msd);
    SPrintCharPair(cursor + 1, lut[value - msd * 100]);
    return cursor + 3;
  }
  if (value < 10000) return TSPrint4Decimals<CHS>(cursor, value, lut4);
  IUC digits8to5 = value / 10000, digits4to1 = value - digits8to5 * 10000;
  CHS* cursor_end;
  if (digits8to5 < 10) {
    *cursor = CHS('0' + digits8to5);
    cursor_end = cursor + 1;
  }
  else if (digits8to5 < 100) {
    SPrintCharPair(cursor, lut[digits8to5]);
    cursor_end = cursor + 2;
  }
  else if (digits8to5 < 1000) {
    IUC msd = digits8to5 / 100;
    *cursor = CHS('0' + msd);
    SPrintCharPair(cursor + 1, lut[digits8to5 - msd * 100]);
    cursor_end = cursor + 3;
  }
  else cursor_end = TSPrint4Decimals<CHS>(cursor, digits8to5, lut4);
  return TSPrint4Decimals<CHS>(cursor_end, digits4to1, lut4);
}

/* Prints the value in as few digits as it needs, with no socket checking.
@param cursor A socket with at least TUIntCharsMax<IU>() free characters.
@return The nil terminator that was written.
@warning This function DOES NOT do any error checking! */
template<typename IU = IUW, typename CHS = CHR, bool Use4 = false>
CHS* TSPrintUnsignedUnchecked(CHS* cursor, IU value) {
  static_assert(sizeof(IU) <= 8, "Puff prints at most 64-bit integers.");
  const IUB* lut = BinaryLUTDecimals();

  if constexpr (sizeof(IU) >= 4) {
    constexpr IU k1e8 = IU(100000000ULL);
    if (value >= k1e8) {
      if constexpr (sizeof(IU) == 4) {  //< IUC: nine or ten digits.
        IUC ui4 = IUC(value), msd = ui4 / 100000000;
        IUC lsd = ui4 - 100000000 * msd;
        if (msd >= 10) {
          SPrintCharPair(cursor, lut[msd]);
          if constexpr (Use4) {
            return TSPrintNil<CHS>(
              TSPrint8Decimals4<CHS>(cursor + 2, lsd, BinaryLUTDecimals4()));
          }
          return TSPrintNil<CHS>(TSPrint8Decimals<CHS>(cursor + 2, lsd, lut));
        }
        *cursor = CHS('0' + msd);
        if constexpr (Use4) {
          return TSPrintNil<CHS>(
            TSPrint8Decimals4<CHS>(cursor + 1, lsd, BinaryLUTDecimals4()));
        }
        return TSPrintNil<CHS>(TSPrint8Decimals<CHS>(cursor + 1, lsd, lut));
      }
      else {  //< IUD: nine to twenty digits.
        IUD ui8 = IUD(value), msd = ui8 / 100000000ULL;
        IUC lsd = IUC(ui8 - 100000000ULL * msd);
        if (msd >= 100000000ULL) {  //< Seventeen to twenty digits.
          IUC hi = IUC(msd / 100000000ULL);
          IUC mid = IUC(msd - 100000000ULL * IUC(hi));
          CHS* cursor_end;
          if constexpr (Use4) {
            cursor_end = TSPrintUpTo8Digits4<CHS>(cursor, hi, lut,
              BinaryLUTDecimals4());
            cursor_end = TSPrint8Decimals4<CHS>(cursor_end, mid,
              BinaryLUTDecimals4());
            cursor_end = TSPrint8Decimals4<CHS>(cursor_end, lsd,
              BinaryLUTDecimals4());
            return TSPrintNil<CHS>(cursor_end);
          }
          else {
            if (hi >= 1000) {
              IUC digits43 = hi / 100;
              SPrintCharPair(cursor, lut[digits43]);
              SPrintCharPair(cursor + 2, lut[hi - 100 * digits43]);
              cursor_end = cursor + 4;
            }
            else if (hi >= 100) {
              IUC msd3 = hi / 100;
              *cursor = CHS('0' + msd3);
              SPrintCharPair(cursor + 1, lut[hi - 100 * msd3]);
              cursor_end = cursor + 3;
            }
            else if (hi >= 10) {
              SPrintCharPair(cursor, lut[hi]);
              cursor_end = cursor + 2;
            }
            else {
              *cursor = CHS('0' + hi);
              cursor_end = cursor + 1;
            }
            cursor_end = TSPrint8Decimals<CHS>(cursor_end, mid, lut);
            cursor_end = TSPrint8Decimals<CHS>(cursor_end, lsd, lut);
            return TSPrintNil<CHS>(cursor_end);
          }
        }
        CHS* cursor_end;  //< Nine to sixteen digits.
        if constexpr (Use4) {
          cursor_end = TSPrintUpTo8Digits4<CHS>(cursor, IUC(msd), lut,
            BinaryLUTDecimals4());
          cursor_end = TSPrint8Decimals4<CHS>(cursor_end, lsd,
            BinaryLUTDecimals4());
        }
        else {
          cursor_end = TSPrintUpTo8Digits<CHS>(cursor, IUC(msd), lut);
          cursor_end = TSPrint8Decimals<CHS>(cursor_end, lsd, lut);
        }
        return TSPrintNil<CHS>(cursor_end);
      }
    }
  }
  if constexpr (Use4) {
    return TSPrintNil<CHS>(TSPrintUpTo8Digits4<CHS>(cursor, IUC(value), lut,
      BinaryLUTDecimals4()));
  }
  return TSPrintNil<CHS>(TSPrintUpTo8Digits<CHS>(cursor, IUC(value), lut));
}

/* Prints the value through a local buffer and copies it only if it fits, so an
undersized socket is never written to.
@return Nil upon socket overflow and a pointer to the nil-term CHS upon
success. */
template<typename IU, typename CHS, bool Use4>
_PuffNoInline CHS* TSPrintUnsignedTightFallback(CHS* cursor, CHS* stop,
  IU value) {
  CHS text[TUIntCharsMax<IU>()];
  CHS* nil = TSPrintUnsignedUnchecked<IU, CHS, Use4>(text, value);
  ISN length = ISN(nil - text);
  if (length >= ISN(stop - cursor)) return _NilP;
  for (ISN i = 0; i <= length; ++i) cursor[i] = text[i];
  return cursor + length;
}

/* Prints the given value to the given socket.
@return Nil upon socket overflow and a pointer to the nil-term CHS upon
success. Nothing is written to the socket when it overflows.
@param cursor The beginning of the socket.
@param stop    The stop address of the socket.
@param value   The value to write.
@param Use4    Use the four-digit LUT instead of the two-digit one. */
template<typename IU = IUW, typename CHS = CHR, bool Use4 = false>
CHS* TSPrintUnsigned(CHS* cursor, CHS* stop, IU value) {
  static_assert(sizeof(IU) <= 8, "Puff prints at most 64-bit integers.");
  if (IsErrorSocket(cursor, stop)) return _NilP;
  if (stop - cursor >= TUIntCharsMax<IU>()) {
    return TSPrintUnsignedUnchecked<IU, CHS, Use4>(cursor, value);
  }
  return TSPrintUnsignedTightFallback<IU, CHS, Use4>(cursor, stop, value);
}

template<typename IU = IUD, typename CHS = CHR, bool Use4 = false>
inline CHS* TSPrintUnsigned(CHS* socket, ISW size, IU value) {
  return TSPrintUnsigned<IU, CHS, Use4>(socket, socket + size, value);
}

#undef _PuffNoInline

template<typename CHS = CHR, typename CHT = CHD>
inline CHS* TSPrint(CHS* start, CHS* stop, IUD value) {
  return TSPrintUnsigned<IUD, CHS>(start, stop, value);
}

template<typename CHS = CHR, typename CHT = CHD>
inline CHS* TSPrint(CHS* start, ISW size, IUD value) {
  return TSPrintUnsigned<IUD, CHS>(start, size, value);
}

#if _CPUSize < 64
template<typename CHS = CHR, typename CHT = CHD>
inline CHS* TSPrint(CHS* start, CHS* stop, IUC value) {
  return TSPrintUnsigned<IUC, CHS>(start, stop, value);
}

template<typename CHS = CHR, typename CHT = CHD>
inline CHS* TSPrint(CHS* start, ISW size, IUC value) {
  return TSPrintUnsigned<IUC, CHS>(start, size, value);
}
#else
template<typename CHS = CHR, typename CHT = CHD>
inline CHS* TSPrint(CHS* start, CHS* stop, IUC value) {
  return TSPrint<CHS, CHT>(start, stop, IUD(value));
}

template<typename CHS = CHR, typename CHT = CHD>
inline CHS* TSPrint(CHS* start, ISW size, IUC value) {
  return TSPrint<CHS, CHT>(start, size, IUD(value));
}
#endif

/* Writes the give value to the given socket as an ASCII string.
@return Nil upon socket overflow and a pointer to the nil-term CHS upon
success.
@param utf The text formatter to utf to.
@param value The value to write. */
template<typename IS = ISD, typename IU = IUD, typename CHS = CHR>
inline CHS* TSPrintSigned(CHS* start, CHS* stop, IS value) {
  if (IsErrorSocket(start, stop)) return _NilP;
  if (value >= 0) {
    return TSPrintUnsigned<IU, CHS>(start, stop, IU(value));
  }
  *start++ = '-';
  return TSPrintUnsigned<IU, CHS>(start, stop, IU(-IS(value)));
}

/* Writes the give value to the given socket as an ASCII string.
@return Nil upon socket overflow and a pointer to the nil-term CHS upon
success.
@param utf The text formatter to utf to.
@param value The value to write. */
template<typename IS = ISD, typename IU = IUD, typename CHS = CHR>
inline CHS* TSPrintSigned(CHS* start, ISW size, IS value) {
  return TSPrintSigned<IS, IU, CHS>(start, start + size, value);
}

template<typename CHS = CHR, typename CHT = CHD>
inline CHS* TSPrint(CHS* start, CHS* stop, ISD value) {
  return TSPrintSigned<ISD, IUD, CHS>(start, stop, value);
}
template<typename CHS = CHR, typename CHT = CHD>
inline CHS* TSPrint(CHS* start, ISW size, ISD value) {
  return TSPrintSigned<ISD, IUD, CHS>(start, size, value);
}

#if _CPUSize < 64
template<typename CHS = CHR, typename CHT = CHD>
inline CHS* TSPrint(CHS* start, CHS* stop, ISC value) {
  return TSPrintSigned<ISC, IUC, CHS>(start, stop, value);
}
template<typename CHS = CHR, typename CHT = CHD>
inline CHS* TSPrint(CHS* start, ISW size, ISC value) {
  return TSPrintSigned<ISC, IUC, CHS>(start, size, value);
}
#else
template<typename CHS = CHR, typename CHT = CHD>
inline CHS* TSPrint(CHS* start, CHS* stop, ISC value) {
  return TSPrint<CHS, CHT>(start, stop, ISD(value));
}
template<typename CHS = CHR, typename CHT = CHD>
inline CHS* TSPrint(CHS* start, ISW size, ISC value) {
  return TSPrint<CHS, CHT>(start, size, ISD(value));
}
#endif
}  //< namespace _
#endif

#if _Seam >= _CrabsFToS
#if _Seam == _CrabsFToS
#include "_Debug.h"
#define D_COUT_FLOAT_BINARY(integer, decimals, decimal_count) \
Print("\nBinary:\"");                                       \
TPrintBinary(value);                                        \
PrintNL()
#else
#include "_Release.h"
#define D_COUT_FLOAT_BINARY(integer, decimals, decimal_count)
#endif

namespace _ {

inline void FloatBytes(FPC value, CHA& byte_0, CHA& byte_1, CHA& byte_2,
  CHA& byte_3) {
  IUC ui_value = *TRef<IUC>(&value);
  byte_0 = CHA(ui_value);
  byte_1 = CHA(ui_value >> 8);
  byte_2 = CHA(ui_value >> 16);
  byte_3 = CHA(ui_value >> 24);
}

inline void FloatBytes(FPD value, CHA& byte_0, CHA& byte_1, CHA& byte_2,
  CHA& byte_3, CHA& byte_4, CHA& byte_5, CHA& byte_6, CHA& byte_7) {
  IUD ui_value = *TRef<IUD>(&value);
  byte_0 = CHA(ui_value);
  byte_1 = CHA(ui_value >> 8);
  byte_2 = CHA(ui_value >> 16);
  byte_3 = CHA(ui_value >> 24);
  byte_4 = CHA(ui_value >> 32);
  byte_5 = CHA(ui_value >> 40);
  byte_6 = CHA(ui_value >> 48);
  byte_7 = CHA(ui_value >> 56);
}

template<typename CHS = CHR>
CHS* TSPrint3(CHS* string, CHS* stop, CHS a, CHS b, CHS c) {
  if (IsError(string) || string + 3 >= stop) return _NilP;
  *string++ = a;
  *string++ = b;
  *string++ = c;
  return string;
}

/* Extracts the bits between LSb_ and MSb_ (inclusive). */
template<typename IS, ISN MSb_, ISN LSb_>
IS TMiddleBits(IS value) {
  //                              b15 ---vv--- b8
  // Example: TMiddleBits<ISC, 15, 7> (0xff00)
  //          Expecting 0xff
  enum {
    Size = sizeof(IS) * 8,
    MSbNatural = (MSb_ < 0) ? 0 : MSb_,
    LSbLNatural = (LSb_ < 0) ? 0 : LSb_,
  };
  if (LSbLNatural > MSbNatural) {
    return IS(0);
  }
  IS count = MSbNatural - LSbLNatural + 1;
  IS mask = (count >= Size) ? ~IS(0) : (IS(1) << count) - 1;
  return (value >> LSbLNatural) & mask;
}

/* Searches for the highest MSb asserted.
@return -1 */
template<typename IU>
ISC TMSbAssertedReverse(IU value) {
  for (ISC i = sizeof(IU) * 8 - 1; i > 0; --i)
    if ((value >> i) != 0) return i;
  return -1;
}

/* A decimal number in floating-point format.
To use this class the sizeof (Float) must equal the sizeof (IU) and sizeof
(IS).
*/
template<typename Float = FPW, typename IS = ISC, typename IU = IUW>
class TDecimalFloat {
  IU f;
  IS e;

public:
  enum {
    SizeMax = 8,
    Size = sizeof(Float) > SizeMax ? 0 : sizeof(Float),
    SizeBits = Size * 8,
    MSb = SizeBits - 1,
    StringLengthMax = 24,
    ExponentSizeBits = (sizeof(Float) == 2) ? 5
                     : (sizeof(Float) == 4) ? 8 
                     : (sizeof(Float) == 8) ? 11
                     : 15,
    CoefficientSize = SizeBits - ExponentSizeBits - 1,
    MantissaSize = SizeBits - ExponentSizeBits - 1,
    ExponentMaskUnshifted = (sizeof(Float) == 2) ? 0xf
                          : (sizeof(Float) == 4) ? 0x7f
                          : (sizeof(Float) == 8) ? 0x3FF
                          : 0,
    ExponentBias = ExponentMaskUnshifted + CoefficientSize,
    ExponentMin = -ExponentBias,
  };

  // Constructs an uninitialized floating-point number_.
  TDecimalFloat() : f(0), e(0) {}

  inline static IU Coefficient(IU decimal) {
    return (decimal << (ExponentSizeBits + 1)) >> (ExponentSizeBits + 1);
  }

  // Converts a Float to a TDecimalFloat
  TDecimalFloat(Float value) {
    IU ui = *TRef<IU>(&value);

    IU biased_e = TMiddleBits<IU, MSb - 1, MantissaSize>(ui);
    IU coefficient = Coefficient(ui);
    if (biased_e != 0) {
      f = coefficient + (IU(1) << MantissaSize);
      e = biased_e - ExponentBias;
    }
    else {
      f = coefficient;
      e = ExponentMin + 1;
    }
  }

  TDecimalFloat(IU f, IS e) : f(f), e(e) {}

  inline static IU Exponent(IU decimal) {
    return (decimal << (ExponentSizeBits + 1)) >> (ExponentSizeBits + 1);
  }

  template<typename CHS = CHR>
  static CHS* Print(CHS* socket, CHS* stop, Float value) {
    // Not handling NaN and inf

    if (IsNaN(value)) {
      if (stop - socket < 4) return _NilP;
      socket[0] = 'N';
      socket[1] = 'a';
      socket[2] = 'N';
      socket[3] = 0;
      return socket + 4;
    }
    if (IsInfinite(value)) {
      if (stop - socket < 4) return _NilP;
      IU f = *TRef<IU>(&value);
      socket[0] = (f >> (sizeof(IU) * 8 - 1)) ? '-' : '+';
      socket[1] = 'i';
      socket[2] = 'n';
      socket[3] = 'f';
      socket[4] = 0;
      return socket + 5;
    }

    if (value == 0) {
      return TSPrint3<CHS>(socket, stop, (CHS)'0', (CHS)'.', (CHS)'0');
    }
    if (value < 0) {
      *socket++ = '-';
      value = -value;
    }
    IS k;
    CHS* cursor = Print<CHS>(socket, stop, value, k);
    if (IsError(cursor)) return cursor;
    return Standardize<CHS>(socket, stop, cursor - socket, k);
  }

  static TDecimalFloat IEEE754Pow10(IS e, IS& k) {
    // IS k = static_cast<IS>(ceil((-61 - e) *
    // 0.30102999566398114))

    // + 374; dk must be positive to perform ceiling function on positive
    // values.
    Float scalar = sizeof(Float) == 8 ? 0.30102999566398114 : 0.301029995f,
          dk      = (-61 - e) * scalar + 347;
    k = static_cast<IS>(dk);
    if (k != dk) ++k;

    IS index = (k >> 3) + 1;

    k = -(-IS(348) + (index << 3));
    // decimal exponent no need lookup table.

    _DAssert(index < 87);

    const IU* f_lut = Pow10IntegralLUT();
    const ISB* e_lut = TRef<const ISB>(BinaryPow10Exponents());
    return TDecimalFloat(f_lut[index], e_lut[index]);
  }

  TDecimalFloat Minus(const TDecimalFloat<Float, IS, IU>& value) const {
    _DAssert(e == value.e);
    _DAssert(f >= value.f);
    return TDecimalFloat(f - value.f, e);
  }

#ifdef _DThis
  static void PrintDebugInfo() {
    _DROut("\nSize:");
    _DROut(Size);
    _DROut(" SizeBits:");
    _DROut(SizeBits);
    _DROut(" MSbIndex:");
    _DROut(MSb);
    _DROut(" StringLengthMax:");
    _DROut(StringLengthMax);
    _DROut("\nExponentSizeBits:");
    _DROut(ExponentSizeBits);
    _DROut(" CoefficientSize:");
    _DROut(CoefficientSize);
    _DROut(" MantissaSize:");
    _DROut(MantissaSize);
    _DROut("\nExponentMaskUnshifted:");
    _DROut(ExponentMaskUnshifted);
    _DROut(" ExponentBias:");
    _DROut(ExponentBias);
    _DROut(" ExponentMin ():");
    _DROut(ExponentMin);
    _DROut("\n\n");
  }
#endif

  inline TDecimalFloat Multiply(IUB rhs_f, ISB rhs_e) const {
    IUC p = IUC(f) * IUC(rhs_f);
    IUB h = p >> 16;
    IUB l = IUB(p);
    if (l & (IUB(1) << 15))  // rounding
      h++;
    return TDecimalFloat(h, e + rhs_e + 16);
  }

  inline TDecimalFloat Multiply(IUC rhs_f, ISC rhs_e) const {
    IUD p = IUD(f) * IUD(rhs_f);
    IUC h = p >> 32;
    IUC l = IUC(p);
    if (l & (IUC(1) << 31))  // rounding
      h++;
    return TDecimalFloat(h, e + rhs_e + 32);
  }

  inline TDecimalFloat Multiply(IUD rhs_f, ISD rhs_e) const {
#if USING_VISUAL_CPP_X64
    IUD h;
    IUD l = _umul128(f, rhs_f, &h);
    if (l & (IUD(1) << 63))  // rounding
      h++;
    return TDecimalFloat(h, e + rhs_e + 64);
#elif USING_GCC
    unsigned __int128 p = static_cast<unsigned __int128>(f) * static_cast<unsigned __int128>(rhs_f);
    IUD h = static_cast<IUD>(p >> 64);
    IUD l = static_cast<IUD>(p);
    if (l & (IUD(1) << 63))  // rounding
      h++;
    return TDecimalFloat(h, e + rhs_e + 64);
#else
    const IUD M32 = 0xFFFFFFFF;
    const IUD a = f >> 32;
    const IUD b = f & M32;
    const IUD c = rhs_f >> 32;
    const IUD d = rhs_f & M32;
    const IUD ac = a * c;
    const IUD bc = b * c;
    const IUD ad = a * d;
    const IUD bd = b * d;
    IUD tmp = (bd >> 32) + (ad & M32) + (bc & M32);
    tmp += 1U << 31;  /// mult_round
    return TDecimalFloat(ac + (ad >> 32) + (bc >> 32) + (tmp >> 32), e + rhs_e + 64);
#endif
  }

  TDecimalFloat operator*(const TDecimalFloat& rhs) const { return Multiply(rhs.f, rhs.e); }

  inline TDecimalFloat Multiply(IUD rhs_f, ISC rhs_e) const {
    return Multiply(rhs_f, ISD(rhs_e));
  }

  TDecimalFloat operator-(const TDecimalFloat& rhs) const {
    _DAssert(e == rhs.e);
    _DAssert(f >= rhs.f);
    return TDecimalFloat(f - rhs.f, e);
  }

private:
  static inline void Multiply(TDecimalFloat& result, TDecimalFloat& a, TDecimalFloat& b) {}

  static constexpr ISW LUTCount() {
    // @todo Figure out the LUT sizes for Half and Single precision FP
    // numbers.
    return (sizeof(Float) == 4) ? 83 : (sizeof(Float) == 8) ? 83 : 0;
  }

  static const IU* Pow10IntegralLUT() {
    const void* pointer =
      (sizeof(IU) == 4)
      ? Binary32Pow10IntegralPortions()
      : (sizeof(IU) == 8) ? Binary64Pow10IntegralPortions() : _NilP;
    return TRef<const IU>(pointer);
  }

  static void AlignLUT(CHA* origin, ISW size) {
    _DAssert(size);
    ISW lut_count = LUTCount();
    if (size != ((100 + lut_count) * 2 + lut_count * 8)) return;
    IUB* iub_ref = TRef<IUB>(origin);

    for (CHA tens = '0'; tens <= '9'; ++tens)
      for (ISN ones = '0'; ones <= '9'; ++ones)
#if ENDIAN == LITTLE
        * iub_ref++ = (tens << 8) | ones;
#else
        * iub_ref++ = (ones << 8) | tens;
#endif
    const IUB* e_lut = TRef<const IUB>(BinaryPow10Exponents());
    for (ISC i = 0; i < 87; ++i) *iub_ref = e_lut[i];

    IUD* iud_ref = TRef<IUD>(iub_ref);
    const IU* f_lut = Pow10IntegralLUT();
    for (ISC i = 0; i < 87; ++i) *iud_ref = f_lut[i];
  }

  template<typename CHS = CHR>
  static CHS* Print(CHS* socket, CHS* stop, Float value, IS& k) {
    TDecimalFloat v(value);
    TDecimalFloat lower_estimate, upper_estimate;
    v.NormalizedBoundaries(lower_estimate, upper_estimate);

    TDecimalFloat cmk = IEEE754Pow10(upper_estimate.e, k);

    TDecimalFloat W = v.NormalizeBoundary() * cmk,  //
      w_plus = upper_estimate * cmk,        //
      w_minus = lower_estimate * cmk;
    w_minus.f++;
    w_plus.f--;
    return DigitGen<CHS>(socket, stop, W, w_plus, w_plus.f - w_minus.f, k);
  }

  TDecimalFloat NormalizeBoundary() const {
    // IS msba = MSbAsserted(0);
#if defined(_MSC_VER) && defined(_M_AMD64)
    unsigned long index;  //< This is Microsoft's fault.
    _BitScanReverse64(&index, f);
    unsigned long msb_minus_index = MSb - index;
    return TDecimalFloat(f << (MSb - index), e - msb_minus_index);
#else
    TDecimalFloat res = *this;
    IU DpHiddenBit = ((IU)1) << MantissaSize;  // 0x0010000000000000;
    while (!(res.f & (DpHiddenBit << 1))) {
      res.f <<= 1;
      --res.e;
    }
    res.f <<= (MSb - MantissaSize - 1);
    res.e = res.e - (MSb - MantissaSize - 1);
    return res;
#endif
  }

  // static const IU  DpExponentMask = 0x7FF0000000000000,
  //   DpSignificandMask = 0x000FFFFFFFFFFFFF,

  // Normalizes the boundaries.
  void NormalizedBoundaries(TDecimalFloat& m_minus, TDecimalFloat& m_plus) const {
    IU l_f = f,   //< Local copy of f.
      l_e = e;  //< Local copy of e.
    TDecimalFloat pl = TDecimalFloat((l_f << 1) + 1, ((IS)l_e) - 1).NormalizeBoundary();
    ISC cShiftCount = (MantissaSize >= 8) ? 0 : MantissaSize;
    const IU HiddenBit = IU(1) << cShiftCount;
    TDecimalFloat mi = (f == HiddenBit) ? TDecimalFloat((l_f << 2) - 1, e - 2)
               : TDecimalFloat((l_f << 1) - 1, e - 1);
    mi.f <<= mi.e - pl.e;
    mi.e = pl.e;
    m_plus = pl;
    m_minus = mi;
  }

  // Rounds the Grisu estimation closer to the inside of the squeeze.
  static IUC Round(IUC lsd, IU delta, IU rest, IU ten_kappa, IU wp_w) {
    while (rest < wp_w && (delta - rest) >= ten_kappa &&
      (rest + ten_kappa < wp_w ||  /// closer
        (wp_w - rest) >(rest + ten_kappa - wp_w))) {
      --lsd;
      rest += ten_kappa;
    }
    return lsd;
  }

  static inline IUC Pow10(IUC p_1, ISC& kappa) {
    IUC pow_10 = 10;
    if (p_1 < pow_10) {
      kappa = 1;
      return pow_10;
    }
    else if (p_1 < (pow_10 = 100)) {
      kappa = 2;
      return pow_10;
    }
    else if ((p_1 >> 10) == 0) {
      pow_10 = 1000;
      if (p_1 >= pow_10) goto Kappa4;
      kappa = 3;
      return pow_10;
    }
    else if (!(p_1 >> 13)) {
    Kappa4:
      pow_10 = 10000;
      if (p_1 >= pow_10) goto Kappa5;
      kappa = 4;
      return pow_10;
    }
    else if (!(p_1 >> 17)) {
    Kappa5:
      pow_10 = 100000;
      if (p_1 >= pow_10) goto Kappa6;
      kappa = 5;
      return pow_10;
    }
    else if (!(p_1 >> 20)) {
    Kappa6:
      pow_10 = 1000000;
      if (p_1 >= pow_10) goto Kappa7;
      kappa = 6;
      return pow_10;
    }
    else if (!(p_1 >> 24)) {
    Kappa7:
      pow_10 = 10000000;
      if (p_1 >= pow_10) goto Kappa8;
      kappa = 7;
      return pow_10;
    }
    else if (!(p_1 >> 27)) {
    Kappa8:
      pow_10 = 100000000;
      if (p_1 >= pow_10) goto Kappa9;
      kappa = 8;
      pow_10 = pow_10;
    }
    else {  // if (!(p_1 >> 30)) {
    Kappa9:
      pow_10 = 1000000000;
      kappa = 9;
      return pow_10;
    }
    return 0;
  }

  static inline IUC Pow10(IUC p_1, ISD& kappa) {
    IUC pow_10 = 10;
    if (p_1 < pow_10) {
      kappa = 1;
      return pow_10;
    }
    else if (p_1 < (pow_10 = 100)) {
      kappa = 2;
      return pow_10;
    }
    else if ((p_1 >> 10) == 0) {
      pow_10 = 1000;
      if (p_1 >= pow_10) goto Kappa4;
      kappa = 3;
      return pow_10;
    }
    else if (!(p_1 >> 13)) {
    Kappa4:
      pow_10 = 10000;
      if (p_1 >= pow_10) goto Kappa5;
      kappa = 4;
      return pow_10;
    }
    else if (!(p_1 >> 17)) {
    Kappa5:
      pow_10 = 100000;
      if (p_1 >= pow_10) goto Kappa6;
      kappa = 5;
      return pow_10;
    }
    else if (!(p_1 >> 20)) {
    Kappa6:
      pow_10 = 1000000;
      if (p_1 >= pow_10) goto Kappa7;
      kappa = 6;
      return pow_10;
    }
    else if (!(p_1 >> 24)) {
    Kappa7:
      pow_10 = 10000000;
      if (p_1 >= pow_10) goto Kappa8;
      kappa = 7;
      return pow_10;
    }
    else {  // if (!(p_1 >> 27)) {
    Kappa8:
      pow_10 = 100000000;
      kappa = 8;
      pow_10 = pow_10;
    }
    return 0;
  }

  /* Prints the integer portion of the floating-point number_.
  @return Nil upon failure or a pointer to the nil-term CHS upon success. */
  template<typename CHS = CHR>
  static CHS* DigitGen(CHS* start, CHS* stop, const TDecimalFloat& w,
    const TDecimalFloat& m_plus, IU delta, IS& k) {
    TDecimalFloat one(((IU)1) << (-m_plus.e), m_plus.e), wp_w = m_plus.Minus(w);
    IUC d, pow_10, p_1 = static_cast<IUC>(m_plus.f >> -one.e);
    IU p_2 = m_plus.f & (one.f - 1);
    IS kappa;
    pow_10 = Pow10(p_1, kappa);
    const IU* f_lut = Pow10IntegralLUT();
    while (kappa > 0) {
      IUC d;
      d = p_1 / pow_10;
      p_1 -= d * pow_10;

      if (start >= stop) return _NilP;

      if (d) start = TSPrintDecimal<CHS>(start, d);

      --kappa;
      IU tmp = (static_cast<IU>(p_1) << -one.e) + p_2;

      if (tmp <= delta) {
        k += kappa;
        IU pow_10_f = f_lut[kappa];
        d = Round(d, delta, tmp, pow_10_f << -one.e, wp_w.f);
        return start;
      }
    }

    for (;;) {  // kappa = 0
      p_2 *= 10;
      delta *= 10;
      d = static_cast<IUC>(p_2 >> -one.e);
      if (start >= stop) return _NilP;
      if (d) *start++ = '0' + d;
      p_2 &= one.f - 1;
      --kappa;
      if (p_2 < delta) {
        k += kappa;
        IU pow_10_f = f_lut[-kappa];
        d = Round(d, delta, p_2, one.f, wp_w.f * pow_10_f);
        return start;
      }
    }

    switch (kappa) {  // Load integer pow_10 from the i-cache.
    case 1:
      d = p_1;
      p_1 = 0;
      return start;
    case 2:
      pow_10 = 10;
      return start;
    case 3:
      pow_10 = 100;
      return start;
    case 4:
      pow_10 = 1000;
      return start;
    case 5:
      pow_10 = 10000;
      return start;
    case 6:
      pow_10 = 100000;
      return start;
    case 7:
      pow_10 = 1000000;
      return start;
    case 8:
      pow_10 = 10000000;
      return start;
    case 9:
      pow_10 = 100000000;
      return start;
    case 10:
      pow_10 = 1000000000;
      return start;
    }
    return start;
  }

  /* Shifts the given string up by given char_count. */
  template<typename CHS = CHR>
  static void ShiftUp(CHS* start, ISW char_count) {
    CHS* stop = start + char_count;
    while (char_count) *stop++ = *start++;
  }

  /* Converts the Grisu2 output to a standardized/easier-to-read format. */
  template<typename CHS = CHR>
  static CHS* Standardize(CHS* start, CHS* stop, ISW length, IS k) {
    const ISW KK = length + k;  // 10^(kk-1) <= v < 10^kk
    CHS* nil_term_char;
    if (length <= KK && KK <= 21) {  // 1234e7 -> 12340000000
      for (ISW i = length; i < KK; i++) start[i] = '0';
      start[KK] = '.';
      start[KK + 1] = '0';
      nil_term_char = &start[KK + 2];
      *nil_term_char = _NIL;
      return nil_term_char;
    }
    else if (0 < KK && KK <= 21) {  // 1234e-2 -> 12.34
      ShiftUp(&start[KK + 1], length - KK);
      start[KK] = '.';
      nil_term_char = &start[length + 1];
      *nil_term_char = _NIL;
      return nil_term_char;
    }
    else if (-6 < KK && KK <= 0) {  // 1234e-6 -> 0.001234
      const ISW offset = 2 - KK;
      ShiftUp(&start[offset], length);
      start[0] = '0';
      start[1] = '.';
      for (ISW i = 2; i < offset; i++) start[i] = '0';
      nil_term_char = &start[length + offset];
      *nil_term_char = 0;
      return nil_term_char;
    }
    else if (length == 1) {
      // 1e30
      start[1] = 'e';
      return TSPrintSigned<ISW, IUW, CHS>(start + 2, stop, KK - 1);
    }
    // else 1234e30 -> 1.234e33
    ShiftUp(&start[2], length - 1);

    *(++start)++ = '.';
    *start++ = 'e';
    return TSPrintSigned<ISW, IUW, CHS>(start + length + 2, stop, KK - 1);
  }
};

using Binary32 = TDecimalFloat<FPC, ISC, IUC>;
using Binary64 = TDecimalFloat<FPD, ISC, IUD>;

template<typename CHS = CHR, typename CHT = CHD>
CHS* TSPrint(CHS* start, CHS* stop, FPC value) {
  return TRyuF2S<CHS>(value, start, stop);
}
template<typename CHS = CHR, typename CHT = CHD>
CHS* TSPrint(CHS* start, ISW size, FPC value) {
  return TRyuF2S<CHS>(value, start, size);
}

template<typename CHS = CHR, typename CHT = CHD>
CHS* TSPrint(CHS* start, CHS* stop, FPD value) {
  return TRyuD2S<CHS>(value, start, stop);
}
template<typename CHS = CHR, typename CHT = CHD>
CHS* TSPrint(CHS* start, ISW size, FPD value) {
  return TRyuD2S<CHS>(value, start, size);
}

}  //< namespace _
#endif  //< _Seam >= _CrabsIToS
#endif  //< _CrabsPuffHPP
#undef _DROut
