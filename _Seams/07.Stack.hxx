// Copyright AStarship <https://astarship.net>.
#include "../Stack.hpp"
#if _Seam >= _CrabsStack
#if _Seam == _CrabsStack
#include "../_Debug.h"
#else
#include "../_Release.h"
#endif
#endif
namespace CRTest {
using namespace ::_;

#if _Seam >= _CrabsStack
template<typename T, typename ISZ, typename ISY=ISZ>
void TestStack(const CHA* args) {
  _DROut("Testing AStack<T" << CSizeCodef<T>() << ",IS" <<
         CSizeCodef<ISZ>() << ">...\n");

  AStack<T, ISZ, ISZ, 8> stack;

  _DROut(Linef("\n+---\n| AStack: total:") << stack.Total() << 
         " count:" << stack.Count() << " bytes:" << stack.CBytes() <<
         " size_words:" << stack.SizeWords());
  _DROutOBJ(stack);

  enum { TestCount = 32 };
  _DROut("\n\nPushing " << TestCount << " items on to the Stack...\n");
  T i;
  for (i = 0; i < TestCount; ++i) {
    _DROut("\n| " << i << ".) count:" << stack.Count() <<
           Linef("\n\n+---\n| ") << i << ".) ");
    auto result = stack.Push('0' + i);
    _DROut("\n| Result:" << result);
    _AAssert(result <= stack.Total());
    _DROutOBJ(stack);
    _DAvow(ISZ(i), result);
  }

  _DROut(Headingf("\n\nPopping items off the Stack... ") << "i:" << i << 'n');
  #if _Seam == _CrabsStack
  TStackPrint<::_::ROut, SCK_P>(RefOut(), stack.This());
  #endif
  for (i=i-1; i >= 0; --i) {
    _DROutOBJ(stack);
    auto value = stack.Pop();
    _AAvowIndex(i, value - '0', i);
    _DROut("\n| " << i << ".) Popping " << value << " count:" << stack.Count());
  }
  _DROut("\n\nEnding stack.Count(): " << stack.Count() << " i: " << 
         i << '\n');
  _DROutOBJ(stack);
  _AAssert(stack.Count() == 0);
}
#endif

static const CHA* Stack(const CHA* args) {
#if _Seam >= _CrabsStack
  _ATestBegin;
  _DROut(Headingf("TestStack"));

  /* Memory-model regression (2026-12-10): AStack passed a byte count to the
     Autobuffer, which stores an ELEMENT count and sizes the allocation as
     elements * sizeof(T) + sizeof(header). So Total() returned bytes and every
     allocation was 8x too large (and a request past the BUF overran it). */
  _DROut(Headingf("Testing AStack memory model..."));
  {
    AStack<ISC, ISC, ISW, 8> stack(ISC(4));
    _AAssert(stack.Total() == ISC(4));
    _AAssert(stack.Count() == ISC(0));
    _AAssert((stack.CBytes() == TStackBytes<ISC, ISC, ISW>(ISC(4))));
    _AAssert((IUW(stack.Begin()) & (sizeof(ISC) - 1)) == 0);
  }
  {
    // A request past the BUF must allocate instead of overrunning it.
    AStack<ISC, ISC, ISW, 8> grown(ISC(1000));
    _AAssert(grown.Total() == ISC(1000));
    _AAssert(grown.Count() == ISC(0));
    grown.Begin()[ISC(999)] = ISC(-5);
    _AAssert(grown.Begin()[ISC(999)] == ISC(-5));
  }

  // TestStack<ISC, ISA>(args); //< Illegal!
  TestStack<ISC, ISC>(args);
  TestStack<ISD, ISD>(args);
  TestStack<ISD, ISC>(args);
#endif
  return _NilP;
}
}  //< namespace CRTest
