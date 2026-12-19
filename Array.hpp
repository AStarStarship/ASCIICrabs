// Copyright AStarship <https://astarship.net>.
#pragma once
#ifndef _CrabsArrayHPP
#define _CrabsArrayHPP
#include "Array.h"
#include "ROut.h"
#if _Seam >= _CrabsArray
#include "Autoject.hpp"
#include "Stringf.hpp"
#if _Seam == _CrabsArray
#include "_Debug.h"
#else
#include "_Release.h"
#endif
namespace _ {

/* @ingroup Array
*/

template<ARY_A>
inline ISZ TArrayBytes(ISZ total) {
  return sizeof(ARY) + total * sizeof(T);
}
template<ARY_A>
inline ISZ TArrayBytes(const ARY* origin) {
  return TArrayBytes<ARY_P>(origin->total);
}

/* The maximum autoject size.
The max ASCII Object size is dictated by the max value allowed that can be
aligned up to a multiple of 8 (i.e. 64-bit word boundary).
template<typename ISZ = ISW>
inline ISZ TArraySizeMax() {
  ISZ total = 0;
  return (~total) - 15;
} */
/* The upper bounds defines exactly how many elements can fit into a space
in memory.
template<typename T = ISW, typename ISZ = ISW, typename Class>
inline ISZ TArraySizeMax() {
  ISZ max_value = ISZ((~ISZ(0)) >> 1);
  return max_value - ISZ(sizeof(IUW) - 1 - sizeof(Class) / sizeof(T));
} */

/* Checks if the given autoject count is in the min max bounds of an ASCII
Object.
template<ARY_A>
inline BOL TArrayCountIsValid(ISZ index, ISZ count_min) {
  return (index >= count_min) && (index < TArraySizeMax<T, ISZ>());
} */

/* Gets the begin byte. */
template<ARY_A>
inline T* TArrayBegin(void* origin) {
  return TRef<T>(ISW(origin) + ISW(sizeof(ISZ)));
}
template<ARY_A>
inline const T* TArrayBegin(const void* origin) {
  return CRef<T>(TArrayBegin<T, ISZ>(CRef<void>(origin)));
}

/* Gets the start byte of the ASCII Object data section. */
template<ARY_A>
inline T* TArrayStart(void* origin) {
  return TArrayBegin<T, ISZ>(origin);
}
template<ARY_A>
inline const T* TArrayStart(const void* origin) {
  return TArrayBegin<T, ISZ>(origin);
}

/* Gets the begin byte. */
template<ARY_A>
inline T* TArrayStop(void* origin, ISZ bytes) {
  return TRef<T>(origin, bytes);
}
template<ARY_A>
inline const T* TArrayStop(const void* origin, ISZ bytes) {
  return CRef<T>(TArrayBegin(CRef<void>(origin), bytes));
}
template<ARY_A>
inline T* TArrayStop(void* origin) {
  return TArrayStop<T, ISZ>(origin, TSize<ISZ>(origin));
}
template<ARY_A>
inline const T* TArrayStop(const void* origin) {
  return TArrayStop<T, ISZ>(origin, TSize<ISZ>(origin));
}

/* Fills the data section with the fill_char. */
template<ARY_A>
inline T* TArrayFill(void* origin, CHA fill_char = 0) {
  ISZ bytes_data = TRef<ARY>(origin)->total * sizeof(T);
  return ArrayFill(TArrayBegin<ARY_P>(origin), bytes_data, fill_char);
}

/* Prints the item to the printer. */
template<typename Printer, ARY_A>
Printer& TArrayPrint(Printer& o, const ARY* item) {
  ISZ size = item->total;
  o << Linef("\n+---\nTArray<ISZ") << CSizeCodef<ISZ>()
    << "> size:" << size;
  if (size == 0) return o;
  T* items = TArrayStart<T, ISZ>(item),
   * items_end = items + size;
  o << *items++;
  while (items < items_end)
    o << ", " << *items++;
  return o << Linef("\n+---");
}

/* Prints the item to the printer. */
template<ARY_A, typename Printer>
Printer& TArrayPrintLines(Printer& o, const ARY* item) {
  ISZ size = item->total;
  o << Linef("\n+---\nTArray<ISZ") << CSizeCodef<ISZ>()
    << "> size:" << size << '\n';
  if (size == 0) return o;
  T* items = TArrayStart<T, ISZ>(item);
  ISZ i = 0;
  for (; i < size; ++i) {
    o << ',' << items[i];
  }
  return o << Linef("\n+---");
}

// Copies the source to the destination.
template<ARY_A, ISA AlignMask>
ARY* TArrayCopy(void* destination, const void* source) {
  auto dst = TRef<ISZ>(destination);
  auto src = TRef<const ISZ>(source);
  auto dst_count = *dst;
  auto src_count = *src;
  auto result = ArrayCopy(TPtrUp<>(dst + 1, AlignMask),
                        dst_count * sizeof(T),
                        TPtrUp<>(src + 1, AlignMask),
                        src_count * sizeof(T));
  if (result <= 0) return _NilP;
  *dst = src_count;
  return TRef<ARY>(dst);
}

/* Calculates the size in bytes of an array with given element_count. */
template<ARY_A>
inline ISZ TSizeOf(ISZ element_count) {
  return sizeof(T) * element_count;
}

/* Calculates the size in bytes of an array with given element_count including
the Class header. */
template<ARY_A, typename Class>
inline ISZ TSizeOf(ISZ size) {
  return sizeof(T) * size + sizeof(Class);
}

/* Writes the source TArray to the destination. */
template<typename T = IUA, typename ISZ = ISW, typename Class>
ARY* TArrayWrite(ARY* destination, ARY* source,
                         ISZ size) {
  _DAssert(destination);
  _DAssert(source);

  ISW bytes = (ISW)TSizeBytes<T, ISZ, Class>(size);
  if (!ArrayCopy(destination, bytes, source, bytes)) return _NilP;
  return destination;
}

template<typename T = IUA, typename ISZ = ISW, typename Class>
Class* TArrayWrite(IUW* destination, IUW* source, ISZ size) {
  ARY* result =
      TArrayWrite<T, ISZ, Class>(TRef<ARY>(destination),
                                TRef<ARY>(source), size);
  return TRef<IUW>(result);
}

/* Clones the other ASCII Autoject including possibly unused autoject space.
@return Nil upon failure or a pointer to the cloned autoject upon success.
@param socket A raw ASCII Socket to clone.
template<typename T = IUA, typename ISZ = ISW, typename Class>
IUW* TArrayCloneSlow(Autoject& origin) {
  RAMFactory factory = origin.ram;
  IUW* origin = origin.origin;
  // if (IsError(factory) || IsError(origin)) return _NilP;

  ARY* o = TRef<ARY>(origin);
  ISZ size = o->size;
  IUW* clone = TObjectFactoryNew<T, ISZ, ARY>(size);
  return TArrayWrite<T, ISZ, Class>(clone, origin, size);
} */

/* Gets the stop of the TArray. */
template<typename T = CHA, typename ISZ = ISW>
inline T* TArrayStop(ARY* ary) {
  return TArrayStart<T, ISZ>(ary) + ary->total;
}
template<typename T = CHA, typename ISZ = ISW>
inline const T* TArrayStop(const ARY* ary) {
  return CRef<T>(TArrayStop<T, ISZ>(CRef<ARY>(ary)));
}

/* Gets the last IUA in the ASCII Object. */
template<typename T = CHA, typename ISZ = ISW>
inline T* TArrayEnd(ARY* array) {
  return TArrayStop<T, ISZ>(array);
}

/* Gets the last IUA in the ASCII Object. */
template<typename T = CHA, typename ISZ = ISW>
inline const T* TArrayEnd(const ARY* array) {
  return TArrayStop<T, ISZ>(array);
}

/* Inserts the given item into the array, but can't push on top.
@pre items_start must be less than items_stop */
template<typename T>
inline void TArrayInsert_NC(T* items_start, T* items_stop, T item) {
  while (items_start < items_stop) {
    auto read = *(items_stop - 1);
    *items_stop-- = read;
  }
  *items_start = item;
}

/* Inserts the given item at the start array.
@pre You must perform bounds checking before calling this function. */
template<ARY_A>
inline void TArrayInsert_NC(T* elements, ISZ count, T item) {
  return TArrayInsert_NC<T>(elements, elements + count, item);
}

/* Inserts the given item at the index index the elements of the given count.
@pre You must perform bounds checking before calling this function. */
template<ARY_A>
inline void TArrayInsert_NC(T* items, ISZ count, ISZ index, T item) {
  TArrayInsert_NC<T>(items + index, items + count, item);
}

/* Inserts the given item at the start array growing down negative.
@pre items_stop must be less than items_start. */
template<typename T>
inline void TArrayInsertDown_NC(T* items_start, T* items_stop, T item) {
  while (items_start > items_stop) {
    auto read = *(items_stop + 1);
    *items_stop++ = read;
  }
  *items_start = item;
}

/* Inserts the given item at the start array.
@pre You must perform bounds checking before calling this function. */
template<ARY_A>
inline void TArrayInsertDown_NC(T* elements, ISZ index, T item) {
  return TArrayInsertDown_NC<T>(elements, elements + index, item);
}

/* Inserts the given item at the index index the elements of the given count.
@pre You must perform bounds checking before calling this function. */
template<ARY_A>
inline void TArrayInsertDown_NC(T* items, ISZ count, ISZ index, T item) {
  TArrayInsertDown_NC<T>(items + index, items + count, item);
}

template<ARY_A>
inline T* TArrayInsert(T* dest, ISZ dest_total, const T* src, ISZ src_total, 
  ISZ src_offset = 0) {
  ISZ src_stop_count = src_total + src_offset;
  if (dest_total < 0 || src_total < 0 || src_offset < 0 || 
    src_stop_count >= dest_total)
    return _NilP;
  T* dest_start = dest + src_offset,
   * dest_stop = dest + src_stop_count,
   * dest_end  = dest + dest_total;
  const T* src_start = src + src_offset;
  while (dest < dest_start) *dest++ = 0;
  while (dest < dest_stop) *dest++ = *src++;
  while (dest < dest_end ) *dest++ = 0;
}

/* Shifts the elements down starting at the index without deleting the last 
element.
@pre You must perform bounds checking before calling this function. */
template<typename T>
inline void TArrayShift_NC(T* elements, T* end) {
  while (elements < end) {
    *elements = *(elements + 1);
    ++elements;
  }
}
template<ARY_A>
void TArrayShift_NC
(T* elements, ISZ total) {
  if (total < 0) return;
  return TArrayShift_NC<T>(elements, elements + total);
}

/* Shifts the elements down starting at the index element and deletes the index
element at the given index.
@pre You must perform bounds checking before calling this function. */
template<ARY_A>
void TArrayShift(T* elements, T* end, ISZ count = 1) {
  if (count < 1) return;
  auto dez_nutz = elements + count;
  auto read_cursor = dez_nutz;
  while (elements < dez_nutz) {
    auto element = *read_cursor;
    *elements++ = element;
  }
}
template<ARY_A>
void TArrayShift(T* elements, ISZ total, ISZ count = 1) {
  if (total < 0) return;
  return TArrayShift<T>(elements, elements + total, count);
}

/* Shifts the elements above the index down 1. */
template<ARY_A>
void TArrayRemove_NC(T* begin, T* end, ISZ index) {
  if (begin == --end) {
    *begin = 0;
    return;
  }
  begin += index;
  while (begin < end) {
    T e = *(begin + 1);
    *begin++ = e;
  }
}
template<ARY_A>
inline void TArrayRemove_NC(T* begin, ISZ total, ISZ count) {
  return TArrayRemove_NC(begin, begin + total, count);
}

template<ARY_A>
inline void TArrayRemove(T* elements, T* end, ISZ count) {
  if (count < 1) return;
  TArrayRemove_NC<T, ISZ>(elements, end, count);
}

template<ARY_A>
inline void TArrayRemove(T* elements, ISZ total, ISZ count) {
  if (total < 0) return;
  TArrayRemove<T>(elements, elements + total, count);
}

/* An invalid index. */
template<typename ISZ = ISW>
constexpr ISZ CAInvalidIndex() {
  return -1;
}

/* Searches for the item in the elements.
@return An invalid index upon failure or a valid index upon success. */
template<ARY_A>
ISZ TArrayFind(const T* elements, ISZ element_count, const T& Item) {
  for (ISZ i = 0; i < element_count; ++i)
    if (*elements++ == Item) return i;
  return CAInvalidIndex<ISZ>();
}

/* Compares the two memory sockets.
@param start  The start of Array A.
@param stop   The stop of Array A.
@param origin The origin of Array B.
@param end    The end of Array B.
@return True if they are the same and false if they are not. */
inline ISW RAMCompare(const void* a_begin, const void* end_a,
                        const void* b_begin, const void* end_b) {
  return ArrayCompare(a_begin, SizeOf(a_begin, end_a), b_begin,
                      SizeOf(b_begin, end_b));
}

/* Compares the two memory sockets.
@param start  The start of Array A.
@param stop   The stop of Array A.
@param origin The origin of Array B.
@param size   The size of Array B.
@return True if they are the same and false if they are not. */
inline ISW RAMCompare(const void* a_begin, void* a_end, const void* b_begin,
                      ISW b_bytes) {
  return RAMCompare(a_begin, a_end, a_begin,
                    TRef<CHA>(b_begin) + b_bytes);
}

/* Casts RAMCompare to type T. */
template<typename T>
inline T* TArrayCompare(void* a_begin, void* a_end, void* b_begin,
                        ISW b_bytes) {
  return TRef<T*>(RAMCompare(a_begin, a_end, b_begin, b_bytes));
}

/* Copies the total elements from the source ASCII Array to the destination. */
template<typename T, typename Class>
inline ISW TArrayCopy(void* dest, ISW dest_total,
  const void* src, ISW src_count) {
  return ArrayCopy(TRef<void, Class>(dest), dest_total * sizeof(T),
    TRef<void, Class>(src), src_count * sizeof(T));
}
template<typename T, typename Class>
inline ISW TArrayCopy(void* dest, void* dest_end,
  const void* src, ISW src_count) {
  return ArrayCopy(TRef<void, Class>(dest), TDelta<ISW, Class>(dest, dest_end),
    TRef<void, Class>(src), src_count * sizeof(T));
}
template<typename T, typename Class>
inline ISW TArrayCopy(void* dest, ISW dest_total,
  const void* src, const void* src_end) {
  return ArrayCopy(TRef<void, Class>(dest), dest_total * sizeof(T),
    TRef<void, Class>(src), TDelta<ISW, Class>(src, src_end));
}
template<typename T, typename Class>
inline ISW TArrayCopy(void* dest, void* dest_end,
  const void* src, const void* src_end) {
  return ArrayCopy(TRef<void, Class>(dest), TDelta<ISW, Class>(dest, dest_end),
    TRef<void, Class>(src), TDelta<ISW, Class>(src, src_end));
}

/* Copies the data from the source ASCII Object to the destination. */
template<typename Class>
inline ISW TObjectCopy(void* dest, ISW dest_bytes,
  const void* src, ISW src_bytes) {
  return ArrayCopy(TRef<void, Class>(dest), dest_bytes - sizeof(Class),
    TRef<void, Class>(src), src_bytes - sizeof(Class));
}
template<typename Class>
inline ISW TObjectCopy(void* dest, void* dest_end,
  const void* src, ISW src_bytes) {
  return ArrayCopy(TRef<void, Class>(dest), TDelta<ISW, Class>(dest, dest_end),
    TRef<void, Class>(src), src_bytes - sizeof(Class));
}
template<typename Class>
inline ISW TObjectCopy(void* dest, ISW dest_bytes,
  const void* src, const void* src_end) {
  return ArrayCopy(TRef<void, Class>(dest), dest_bytes - sizeof(Class),
    TRef<void, Class>(src), TDelta<ISW, Class>(src, src_end));
}
template<typename Class>
inline ISW TObjectCopy(void* dest, void* dest_end, const void* src,
  const void* src_end) {
  return ArrayCopy(TRef<void, Class>(dest), TDelta<ISW, Class>(dest, dest_end),
    TRef<void, Class>(src), TDelta<ISW, Class>(src, src_end));
}

/* Casts RAMCompare to type T. */
template<typename T>
inline const T* TArrayCompare(const void* a_begin, void* a_end, 
  const void* b_begin, ISW b_bytes) {
  return TRef<const T*>(RAMCompare(a_begin, a_end, b_begin, b_bytes));
}

template<ARY_A, ISZ TotalInit_ = AStackTotalDefault,
         typename BUF = TBUF<TotalInit_, T, ISZ, ARY>, typename Class = Nil>
class AArray {
  Autobuffer<ARY_P, BUF, ARY> aobj_;  //< An Auto-Object.

  constexpr RAMFactory InitRamFactory() {
    return sizeof(BUF) == 0 ? TObjectFactory<ISZ>::StackHeap
                            : TObjectFactory<ISZ>::StackStack;
  }

  inline RAMFactory InitRamFactory(RAMFactory factory) {
    return !factory ? InitRamFactory() : factory;
  }

 public:
  /* Initializes a array of n elements to whatever can fit in the BUF. */
  AArray() {
    _DArrayFill(Begin(), CBytes() - sizeof(ARY));
  }

  /* Attempts to down-size the BUF or creates a dynamically allocated array.
  @param size The number of elements in the Array. */
  AArray(ISZ total) : aobj_(total) {
    _DArrayFill(Begin(), CBytes() - sizeof(ARY));
  }

  AArray(ISZ total, RAMFactory ram) : aobj_(total, ram) {
    _DArrayFill(Begin(), CBytes() - sizeof(ARY));
  }

  /* Copies the items into the obj_.Buffer () with some additional
  empty_elements. */
  AArray(ISZ total, const T* items, ISZ items_count, ISZ items_start = 0)
      : aobj_(total < items_count ? items_count : total) {
    TArrayInsert<ARY_P>(aobj_.AJT(), items, items_count, items_start);
  }

  /* Copies the items into the obj_.Buffer () with some additional
  empty_elements. */
  AArray(const T* items, ISZ items_count)
      : aobj_(items_count) {
    TArrayInsert<ARY_P>(aobj_.AJT(), items, items_count);
  }

  /* Destructs nothing. */
  ~AArray() {}

  inline ISZ Total() { return This()->total; }
  inline ISZ CBytes() { return TArrayBytes<T, ISZ>(Total()); }
  inline ISZ SizeWords() { return CBytes() >> ACPUBytesLog2; }

  /* Gets the 16-bit ASCII Data Type for this Stack. */
  constexpr DTB CType() { return VTSCKBits | CATypePOD<T>(); }

  /* Gets this auto-object. */
  inline Autoject& AJT() { return aobj_.AJT(); }

  /* Returns the buffer_. */
  inline IUW* Origin() { return AJT().origin; }

  /* Sets the origin to the given pointer.
  @return Nil if the input is nil. */
  inline IUW* OriginSet(void* socket) {
    return OriginSet(aobj_, socket);
  }

  /* Returns true if the given origin pointer is a valid (non-nil)
     allocation. Used after a Clone/growth to check the RAM factory
     succeeded. A nil origin means the allocation failed. */
  inline BOL PtrIsValid(IUW* origin) const { return origin != _NilP; }

  /* Return the Origin base pointer as type T. */
  template<typename T_ = ARY>
  inline T_* As() { return TRef<T_>(Origin()); }

  /* Creates a clone on the heap.
  @return _NilP if the inputs are invalue */
  inline static ARY* Clone(Autoject& dest, const ARY* src, ISZ total_new = -1, 
                           ISZ count_start = 0, ISZ count_stop = -1) {
    _DAssert(src);
    ISZ total = src->total;
    if (total < 0) return _NilP;
    if (count_stop < 0) count_stop = total;
    if (total_new < 0) total_new = AutojectGrowTotal(total);
    if (count_start < 0 || count_start > total ||
        count_stop < count_start || count_stop > total)
      return _NilP;
#ifdef _DThis
    _DROut("\nAuto-growing Stack...\nBefore:");
    TArrayPrint<ROut, T, ISZ>(RefOut(), src);
#endif
    ISZ count_new = count_stop - count_start,
        bytes_copy = count_new * sizeof(T),
        bytes      = sizeof(ARY) + total_new * sizeof(T);
    IUW* origin_new = dest.ram(_NilP, bytes);
    if (IsError(origin_new) || !origin_new) return _NilP;
    ARY* dest_ary = TRef<ARY>(origin_new);
    dest.origin = origin_new;               //< Callers read growth.origin.
    dest.ram = RAMFactoryHeap(dest.ram);    //< Now owned by the heap.
    *dest_ary = { total_new };
    // Like Fil-C, a fresh allocation starts zeroed: no uninitialised reads and
    // no information left over from whatever occupied the block before.
    ArrayFill(TRef<void>(dest_ary, sizeof(ARY)), total_new * sizeof(T), 0);
    ArrayCopy(TRef<void>(dest_ary, sizeof(ARY)), bytes_copy,
              TRef<void>(src, sizeof(ARY)) + count_start * sizeof(T),
              bytes_copy);
#ifdef _DThis
    _DROut("\nResult:");
    TArrayPrint<ROut, T, ISZ>(RefOut(), dest_ary);
#endif
    dest_ary->total = total_new;
    return dest_ary;
  }

  /* Clones the other object including the total, growing if necessary.
  @return true upon success and false upon failure. */
  inline ARY* Clone(ARY* src) {
    if (IsError(src)) return _NilP;
    ARY* ths = This();
    ISZ this_total = ths->total,
        src_total = src->total;
    if (this_total <= 0 || src_total <= 0)
      return TRef<ARY>(AErrorInvalidInput);
    ISZ total_new = this_total + src_total;
    ARY* grown = Resize(total_new, 0, this_total);
    if (!grown) return _NilP;
    ArrayCopy(TRef<void>(grown, sizeof(ARY)) + this_total * sizeof(T),
              src_total * sizeof(T),
              TRef<void>(src, sizeof(ARY)), src_total * sizeof(T));
    return grown;
  }

  /* Resizes the Array to the new total, growing if necessary. */
  inline ARY* Resize(ISZ total_new = -1) {
    ARY* ths = This();
    ISZ total = ths->total;
    _DAssert(total >= 0);
    if (total_new < 0) total_new = AutojectGrowTotal(total);
    if (total_new <= total) return ths;

    Autoject& ajt = AJT();
    Autoject growth = { _NilP, ajt.ram };
    if (!Clone(growth, ths, total_new)) return _NilP;
    Delete(ajt);
    ajt.origin = growth.origin;
    ajt.ram = growth.ram;
    return TRef<ARY>(ajt.origin);
  }

  /* Checks if the given index is a valid element.
  @return true if the index is in bounds. */
  inline BOL InBounds(ISZ index) {
    return index >= 0 && index < Total();
  }

  /* Points to the begin element in the origin. */
  /* The Autobuffer header is ARY (the TArray), not AArray's `Class` template
  parameter, so the payload offset is sizeof(ARY). */
  inline T* Begin() { return TRef<T>(This(), sizeof(ARY)); }

  /* Points to the end element after the origin. */
  inline T* End() { return Begin() + Total(); }

  /* Gets the element at the given index.
  @return T() when the index is out of bounds (debug builds assert).
  @param index The index of the element to get. */
  inline T Get(ISZ index) {
    if (!InBounds(index)) {
      _DAssert(false);
      return T();
    }
    return Begin()[index];
  }

  /* Returns true if the given address is inside this array's payload.
  @return false upon failure. */
  inline BOL Contains(void* address) {
    return address >= TRef<void>(Begin()) && address < TRef<void>(End());
  }

  /* Resizes array to the new_total, potentially shrinking the count or growing 
  if necessary. */
  // NOTE: no default arguments here. This overload and Resize(ISZ) were
  // both viable for a single argument, so every AArray::Resize call was
  // ambiguous and did not compile. Three arguments disambiguate them.
  inline ARY* Resize(ISZ total_new, ISZ count_start, ISZ count_stop) {
    ARY* t = This();
    ISZ total = t->total;
    if (total_new < 0) total_new = AutojectGrowTotal(total);
    if (total_new <= total) return t;
    Autoject growth = { _NilP, AJT().ram };
    ARY* result = Clone(growth, t, total_new, count_start, count_stop);
    if (!result) return _NilP;
    Autoject& ths = AJT();
    Delete(ths);                      //< Free the OLD buffer before swapping.
    ths.origin = growth.origin;
    ths.ram = growth.ram;
    return TRef<ARY>(ths.origin);
  }

  /* Gets this ASCII Object. */
  inline ARY* This() {
    return TRef<ARY>(aobj_.Origin());
  }

  /* Prints this object to a Printer. */
  template<typename Printer>
  inline Printer& PrintTo(Printer& o) {
    return TArrayPrint<Printer, T, ISZ>(o, This());
  }

  /* Gets a reference to the given element index.
  An out-of-bounds index is clamped to a shared sink in release builds and
  asserted in debug builds, so a bad index can never touch memory outside this
  array. ASCIICrabs is single-threaded by design, so the sink is one element.
  @param index The index of the element to get. */
  inline T& operator[](ISZ index) {
    if (!InBounds(index)) {
      _DAssert(false);
      static T sink = T();
      return sink;
    }
    return Begin()[index];
  }

  /* Gets a const reference to the given element index. */
  inline const T& operator[](ISZ index) const { return Begin()[index]; }
};
//< @endingroup Array
}  //< namespace _
#endif //< _Seam >= _CrabsArray
#endif  //< _CrabsArrayHPP