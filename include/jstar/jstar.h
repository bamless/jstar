/**
 * MIT License
 *
 * Copyright (c) 2025 Fabrizio Pietrucci
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#ifndef JSTAR_H
#define JSTAR_H

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#include "buffer.h"  // IWYU pragma: export
#include "conf.h"    // IWYU pragma: export
#include "parse/lex.h"

// -----------------------------------------------------------------------------
// FORWARD DECLARATIONS
// -----------------------------------------------------------------------------

// The J* virtual machine
typedef struct JStarVM JStarVM;

// J* native registry
typedef struct JStarNativeReg JStarNativeReg;

// A C function callable from J*
typedef bool (*JStarNative)(JStarVM* vm);

// A generic function that handles all memory allocations/frees done  by jstar
typedef void* (*JStarRealloc)(void* ptr, size_t oldSz, size_t newSz);

// JStarSymbol is an handle to a resolved method, field or global variable
typedef struct JStarSymbol JStarSymbol;

// Generic error code used by several J* API functions
typedef enum JStarResult {
    JSR_SUCCESS,          // The VM successfully executed the code
    JSR_SYNTAX_ERR,       // A syntax error has been encountered in parsing
    JSR_COMPILE_ERR,      // An error has been encountered during compilation
    JSR_RUNTIME_ERR,      // An unhandled exception has reached the top of the stack
    JSR_DESERIALIZE_ERR,  // An error occurred during deserialization of compiled code
    JSR_VERSION_ERR,      // Incompatible version of compiled code
} JStarResult;

// Import result struct, contains a resolved module's code and native registry
typedef struct JStarImportResult {
    const void* code;         // The resolved module code (source or binary)
    size_t codeLength;        // Length of the code field
    const char* path;         // The resolved module path (can be fictitious)
    JStarNativeReg* reg;      // Resolved native registry for the module (can be NULL)
    void (*finalize)(void*);  // Finalization callback. Called after a resolved import (can be NULL)
    void* userData;           // Custom user data passed to the finalization function (can be NULL)
} JStarImportResult;

// -----------------------------------------------------------------------------
// HOOKS AND CALLBAKCS
// -----------------------------------------------------------------------------

// J* import callback, invoked when executing `import`s in the VM
typedef JStarImportResult (*JStarImportCB)(JStarVM* vm, const char* moduleName);

// J* error function callback. Invoked when syntax, compilation or dederialization errors are
// encountered.
typedef void (*JStarErrorCB)(JStarVM* vm, JStarResult err, const char* file, JStarLoc loc,
                             const char* error);

// Default implementation of the error callback that prints all errors to stderr
JSTAR_API void jsrPrintErrorCB(JStarVM* vm, JStarResult err, const char* file, JStarLoc loc,
                               const char* error);

// -----------------------------------------------------------------------------
// J* VM INITIALIZATION
// -----------------------------------------------------------------------------

// Struct that holds the J* vm configuration options
typedef struct JstarConf {
    size_t startingStackSize;       // Initial stack size in bytes
    size_t firstGCCollectionPoint;  // first GC collection point in bytes
    int heapGrowRate;               // The rate at which the heap will grow after a GC pass
    JStarErrorCB errorCallback;     // Error callback
    JStarImportCB importCallback;   // Import callback (can be NULL)
    JStarRealloc realloc;           // Allocation callback (can be NULL)
    void* userData;                 // User data associated with the VM (can be NULL)
} JStarConf;

// Retuns a JStarConf struct initialized with default values
JSTAR_API JStarConf jsrGetConf(void);

// Allocates a new VM with all the state needed for code execution.
// Does _not_ initialize the runtime; call `jsrInitRuntime` for that.
// If `conf` is NULL, the VM will use the default configuration, as if passing in an unmodified
// `jsrGetConf()`.
JSTAR_API JStarVM* jsrNewVM(const JStarConf* conf);

// Inits the J* runtime, including the core and main module. Must be called prior to executing code.
JSTAR_API void jsrInitRuntime(JStarVM* vm);

// Free a previously obtained VM along with all of its state
JSTAR_API void jsrFreeVM(JStarVM* vm);

// Inits the `argv` list with a list of arguments (usually main arguments).
// Must be called after runtime initialization.
JSTAR_API void jsrInitCommandLineArgs(JStarVM* vm, int argc, const char** argv);

// Gets the custom data associated with the VM at configuration time (if any).
JSTAR_API void* jsrGetCustomData(const JStarVM* vm);

// Breaks J* evaluation at the first chance possible. This function is signal-handler safe.
JSTAR_API void jsrEvalBreak(JStarVM* vm);

// Create a new symbol for use with `jsrCallMethodCached`, `jsrGetFieldCached` and
// `jsrSetFieldCached`. These cached functions behave the same as the non-cached versions, but
// cache the lookup for the same object type in order to speed up subsequent calls.
//
// A symbol represents one stable lookup site: reuse it only for repeated lookups of the same
// name with the same cached API function. Do not share a symbol across different names or between
// different cached operations, otherwise a previous cached lookup may be reused incorrectly.
JSTAR_API JStarSymbol* jsrNewSymbol(JStarVM* vm);

// Frees a symbol created with `jsrNewSymbol`
JSTAR_API void jsrFreeSymbol(JStarVM* vm, JStarSymbol* sym);

// -----------------------------------------------------------------------------
// CODE EXECUTION
// -----------------------------------------------------------------------------

// Evaluate J* bytecode or source code in the context of 'module' (or '__main__' in jsrEval).
//
// JSR_SUCCESS will be returned if the execution completed normally.
// In case of errors, either JSR_SYNTAX_ERR, JSR_COMPILE_ERR, JSR_DESERIALIZE_ERR or JSR_VER_ERR
// will be returned.
//
// All errors will be forwared to the error callback as well. The `path` argument is the file path
// that will be passed to the callback on errors.
JSTAR_API JStarResult jsrEval(JStarVM* vm, const char* path, const void* code, size_t len);
JSTAR_API JStarResult jsrEvalModule(JStarVM* vm, const char* path, const char* module,
                                    const void* code, size_t len);

// Similar to the `jsrEval` family of functions, but takes in a c string of the J* source code to
// evaluate, instead of a sized buffer.
JSTAR_API JStarResult jsrEvalString(JStarVM* vm, const char* path, const char* src);
JSTAR_API JStarResult jsrEvalModuleString(JStarVM* vm, const char* path, const char* module,
                                          const char* src);

// Call any callable object (typically a function, native, class or bound method) that sits on the
// top of the stack along with its arguments.
//
// The state of the stack when calling should be:
//
//  ... [callable][arg1][arg2]...[argn] $top
//          |      |_________________|
//          |               |
//        object        arguments
//
// In case of success true will be returned, and the result will be placed on the top of the
// stack in place of the callable object. The state of the stack after a succesful call will be:
//
//  ... [result] $top [arg1][arg2] ... [argn] <-- the arguments _will_ be popped
//
// If an exception is raised instead, false will be returned and the exception will be placed on
// top of the stack, as if it were a result.
JSTAR_API bool jsrCall(JStarVM* vm, uint8_t argc);

// Similar to the above, but tries to call a method called `name` on an object.
// To call an operator overload, pass one of the `JSR_METHOD_*` names (e.g. `JSR_METHOD_EQ`).
JSTAR_API bool jsrCallMethod(JStarVM* vm, const char* name, uint8_t argc);

// Similar to the above, but caches the method lookup in the provided symbol.
// Can be more efficient if the same method is called multiple times on the same object type.
JSTAR_API bool jsrCallMethodCached(JStarVM* vm, const char* name, uint8_t argc, JStarSymbol* sym);

// -----------------------------------------------------------------------------
// C TO J* VALUE CONVERSION API
// -----------------------------------------------------------------------------

// The converted value is left on the top of the stack
JSTAR_API void jsrPushNumber(JStarVM* vm, double number);
JSTAR_API void jsrPushBoolean(JStarVM* vm, bool boolean);
JSTAR_API void jsrPushStringSz(JStarVM* vm, const char* string, size_t size);
JSTAR_API void jsrPushString(JStarVM* vm, const char* string);
JSTAR_API void jsrPushHandle(JStarVM* vm, void* handle);
JSTAR_API void jsrPushNull(JStarVM* vm);
JSTAR_API void jsrPushList(JStarVM* vm);
JSTAR_API void jsrPushTuple(JStarVM* vm, size_t size);
JSTAR_API void jsrPushTable(JStarVM* vm);
JSTAR_API void jsrPushValue(JStarVM* vm, int slot);
JSTAR_API void* jsrPushUserdata(JStarVM* vm, size_t size, void (*finalize)(void*));

// Push a native function to the top of the stack.
//
// If the passed in `moduleName` is NULL, the native will be registered in the current module if
// there is one (i.e. when called while executing some code inside of a native) or the core module
// instead.
//
// Returns true on success, leaving the native function on top of the stack.
// Retruns false if the module could not be found, leaving an exception on top of the stack.
JSTAR_API bool jsrPushNative(JStarVM* vm, const char* moduleName, const char* name, JStarNative nat,
                             uint8_t argc);

#define jsrDup(vm) jsrPushValue(vm, -1)

// Pop a value from the top of the stack
JSTAR_API void jsrPop(JStarVM* vm);

// Pop n values from the top of the stack
JSTAR_API void jsrPopN(JStarVM* vm, int n);

// The the top-most used api stack slot
JSTAR_API int jsrTop(const JStarVM* vm);

// -----------------------------------------------------------------------------
// J* TO C VALUE CONVERSION API
// -----------------------------------------------------------------------------

JSTAR_API double jsrGetNumber(const JStarVM* vm, int slot);
JSTAR_API bool jsrGetBoolean(const JStarVM* vm, int slot);
JSTAR_API void* jsrGetHandle(const JStarVM* vm, int slot);
JSTAR_API size_t jsrGetStringSz(const JStarVM* vm, int slot);

// BEWARE: The returned string is owned by J* and thus is garbage collected. Never use this buffer
// outside the native where it was retrieved. Also, be careful when popping the original ObjString
// from the stack  while retaining this buffer, because if a GC occurs and the string is not found
// to be reachable it'll be collected.
JSTAR_API const char* jsrGetString(const JStarVM* vm, int slot);

// -----------------------------------------------------------------------------
// OPERATOR API
// -----------------------------------------------------------------------------

// Check if a value is of a certain class.
// Returns true if the object is an instance of the class, false if it's not
// or if `classSlot` doesn't point to a Class object
JSTAR_API bool jsrIs(const JStarVM* vm, int slot, int classSlot);

// Check if two objects are the same. Does _not_ call the `==` overload.
// Returns true if the two objects are the same, false otherwise.
JSTAR_API bool jsrRawEquals(const JStarVM* vm, int slot1, int slot2);

// Check if two J* values are equal. May call the `==` overload.
// Returns true if the two objects are the same, as defined by the `==` method, false otherwise.
JSTAR_API bool jsrEquals(JStarVM* vm, int slot1, int slot2);

// -----------------------------------------------------------------------------
// EXCEPTION API
// -----------------------------------------------------------------------------

// Prints the the stacktrace of the exception at slot 'slot'. If the value at 'slot' is not an
// Exception, it doesn't print anything ad returns successfully
JSTAR_API void jsrPrintStacktrace(JStarVM* vm, int slot);

// Get the stacktrace of the exception at 'slot' and leaves it on top of the stack.
// The stacktrace is a formatted String containing the traceback and the exception error.
// If the value at slot is not an Exception, it places An empty String on top of the stack
// and returns succesfully
JSTAR_API void jsrGetStacktrace(JStarVM* vm, int slot);

// Raises the axception at 'slot'. If the object at 'slot' is not an exception instance it
// raises a TypeException instead
JSTAR_API void jsrRaiseException(JStarVM* vm, int slot);

// Instantiate an exception from "cls" with "err" as an error string and raises it, leaving it on
// top of the stack.
// If "cls" cannot be found in the current module or the core module, a NameException is raised
// instead.
JSTAR_API void jsrRaise(JStarVM* vm, const char* cls, const char* err, ...);

// -----------------------------------------------------------------------------
// LIST API
// -----------------------------------------------------------------------------

// These functions do not perfrom bounds checking, use jsrCheckIndex/Num first if needed.
JSTAR_API void jsrListAppend(JStarVM* vm, int slot);
JSTAR_API void jsrListInsert(JStarVM* vm, size_t i, int slot);
JSTAR_API void jsrListRemove(JStarVM* vm, size_t i, int slot);
JSTAR_API void jsrListGet(JStarVM* vm, size_t i, int slot);

// Returns the length of the list at slot `slot`. Doesn't push length onto the J* stack.
JSTAR_API size_t jsrListGetLength(const JStarVM* vm, int slot);

// -----------------------------------------------------------------------------
// TUPLE API
// -----------------------------------------------------------------------------

// These functions do not perfrom bounds checking, use jsrCheckIndex/Num first if needed.
JSTAR_API void jsrTupleGet(JStarVM* vm, size_t i, int slot);

// Returns the length of the tuple at slot `slot`. Doesn't push length onto the J* stack.
JSTAR_API size_t jsrTupleGetLength(const JStarVM* vm, int slot);

// -----------------------------------------------------------------------------
// ITERATOR API
// -----------------------------------------------------------------------------

// `iterable` is the slot in which the iterable object is sitting and `res` is the slot of the
// result of the last jsrIter call or, if first time calling jsrIter, a slot containing null.
// jsrNext is called to obtain the next element in the iteration. The element will be placed
// on the top of the stack.
JSTAR_API bool jsrIter(JStarVM* vm, int iterable, int res, bool* err);
JSTAR_API bool jsrNext(JStarVM* vm, int iterable, int res);

// Macro that automatically configures the loop to iterate over a J* iterable using jsrIter and
// jsrNext. `iter` is the slot of the iterable we want to iterate over.
//
// USAGE:
// ```c
// JSR_FOREACH(1) {
//     if(err) return false;
//     // ... your code here
//     // slot `-1` contains the current element
// }
// ```
#define JSR_FOREACH(iterSlot)                                                              \
    jsrEnsureStack(vm, 2);                                                                 \
    jsrPushNull(vm);                                                                       \
    for(bool err = false; (jsrIter(vm, iterSlot, -1, &err)                                 \
                               ? (err ? (true) : (err = !jsrNext(vm, iterSlot, -1)), true) \
                               : (jsrPop(vm), false));)

// -----------------------------------------------------------------------------
// SEQUENCE API
// -----------------------------------------------------------------------------

// These functions are similar to jsrTupleGet, jsrListGet/jsrListSet and jsrList/jsrTupleGetLength
// above, but operate on generic types. Usually working with the former is more convenient, as
// some operations cannot fail when applied on Tuples or Lists and therefore require less error
// checking and less stack manipulation. Nonetheless, if you require operating on heterogeneous
// types that may overload `[]` and `[]=`, such as tables or custom types, you should use
// these. Also, they perform bounds checking automatically.

// Returns the result of subscritping the value at `slot` with the value on top of the stack
// In case of success returns true and the result of the operation is placed on top of the stack
// In case of errors returns false and an exception is placed on top of the stack
JSTAR_API bool jsrSubscriptGet(JStarVM* vm, int slot);

// Subscript-assign the value at `slot` with the two values on top of the stack
// The top-most value will be interpreted as the `value` and the second top-most as the `key`
// In case of success returns true and the assigned `value` will be left on top of the stack
// In case of errors returns false and an exception is placed on top of the stack
JSTAR_API bool jsrSubscriptSet(JStarVM* vm, int slot);

// Returns the size of the value at `slot`
// In case of success returns the size
// In case of error returns SIZE_MAX and an exception is placed on top of the stack
JSTAR_API size_t jsrGetLength(JStarVM* vm, int slot);

// -----------------------------------------------------------------------------
// INSTANCE API
// -----------------------------------------------------------------------------

// Set the field `name` of the value at `slot` with the value on top of the stack.
// The value is not popped.
// Returns true in case of success.
// Returns false otherwise leaving an exception on top of the stack.
JSTAR_API bool jsrSetField(JStarVM* vm, int slot, const char* name);

// Set the field `name` of the value at `slot` with the value on top of the stack using the provided
// symbol. The symbol is used to cache the field lookup and can be used to speed up subsequent
// lookups.
JSTAR_API bool jsrSetFieldCached(JStarVM* vm, int slot, const char* name, JStarSymbol* sym);

// Get the field `name` of the value at `slot`.
// Returns true in case of success leaving the result on top of the stack.
// Returns false otherwise leaving an exception on top of the stack.
JSTAR_API bool jsrGetField(JStarVM* vm, int slot, const char* name);

// Get the field `name` of the value at `slot` using the provided symbol.
// The symbol is used to cache the field lookup and can be used to speed up subsequent lookups.
JSTAR_API bool jsrGetFieldCached(JStarVM* vm, int slot, const char* name, JStarSymbol* sym);

// -----------------------------------------------------------------------------
// MODULE API
// -----------------------------------------------------------------------------

// Name of the J* core module. This is the module that contains all of the J* core types and
// functions. The `core` module is available after `jsrInitRuntime` has been invoked on a VM, and
// the defined names in it are also implicitly imported in every other module.
#define JSR_CORE_MODULE "__core__"

// Name of the J* main module. The `main` module is the implicit module in which entry-point J* code
// is typically executed in. This module starts empty, and it is avaible after `jsrInitRuntime` has
// been invoked on a VM.
#define JSR_MAIN_MODULE "__main__"

// Imports module 'moduleName'.
// The import of the module goes through the usual API via `importCallback`.
//
// Returns true on success, leaving the module on top of the stack.
// Returns false on failure, leaving an exception on top of the stack.
JSTAR_API bool jsrImportModule(JStarVM* vm, const char* moduleName);

// Set the global `name` of the module `module` with the value on top of the stack.
// The value is not popped.
//
// If the passed in `moduleName` is NULL, the global will be set in the current module if
// there is one (i.e. when called while executing some code inside of a native) or the core module
// instead.
//
// Returns true in case of success, false if the module could not be found, leaving an exception
// on top of the stack.
JSTAR_API bool jsrSetGlobal(JStarVM* vm, const char* moduleName, const char* name);

// Set the global `name` of the module `module` with the value on top of the stack using the
// provided symbol. The symbol is used to cache the global lookup and speeds up subsequent lookups.
//
// If the passed in `moduleName` is NULL, the global will be set in the current module if
// there is one (i.e. when called while executing some code inside of a native) or the core module
// instead.
//
// Returns true in case of success, false if the module could not be found, leaving an exception
// on top of the stack.
JSTAR_API bool jsrSetGlobalCached(JStarVM* vm, const char* moduleName, const char* name,
                                  JStarSymbol* sym);

// Get the global `name` of the module `module`.
//
// If the passed in `moduleName` is NULL, the global will be searched in the current module if
// there is one (i.e. when called while executing some code inside of a native) or the core module
// instead.
//
// Returns true in case of success leaving the result on the top of the stack.
// Returns false if the module could not be found or the name could not be found in the module,
// leaving an exception on top of the stack.
JSTAR_API bool jsrGetGlobal(JStarVM* vm, const char* moduleName, const char* name);

// Get the global `name` of the module `module` using the provided symbol. The symbol is used to
// cache the global lookup and speeds up subsequent lookups.
//
// If the passed in `moduleName` is NULL, the global will be searched in the current module if
// there is one (i.e. when called while executing some code inside of a native) or the core module
// instead.
//
// Returns true in case of success leaving the result on the top of the stack.
// Returns false if the module could not be found or the name could not be found in the module,
// leaving an exception on top of the stack.
JSTAR_API bool jsrGetGlobalCached(JStarVM* vm, const char* moduleName, const char* name,
                                  JStarSymbol* sym);

// -----------------------------------------------------------------------------
// CLASS API
// -----------------------------------------------------------------------------

// Binds the native at `natSlot` to the class at `clsSlot`.
// Does not perform type checking, the user must ensure `clsSlot` is indeed a Class and `natSlot`
// a Native.
//
// *BEWARE*
//
// Due to the nature of how J* implements inheritance, call this method after the class has been
// defined and *before* any usage of it in order to avoid surprising behavior (for example, not
// finding the native method in a subclass, or failing to invoke the method on an already created
// instance). Usage includes instantiating the class, calling methods on it or using it as a
// superclass.
JSTAR_API void jsrBindNative(JStarVM* vm, int clsSlot, int natSlot);

// -----------------------------------------------------------------------------
// USERDATA API
// -----------------------------------------------------------------------------

// Get the memory associated with the UserDatum at `slot`.
// Does not perform type checking, the user must ensure `slot` is a Userdatum.
JSTAR_API void* jsrGetUserdata(JStarVM* vm, int slot);

// -----------------------------------------------------------------------------
// TYPE CHECKING FUNCTIONS
// -----------------------------------------------------------------------------

// These functions return true if the slot is of the given type, false otherwise
JSTAR_API bool jsrIsNumber(const JStarVM* vm, int slot);
JSTAR_API bool jsrIsInteger(const JStarVM* vm, int slot);
JSTAR_API bool jsrIsString(const JStarVM* vm, int slot);
JSTAR_API bool jsrIsList(const JStarVM* vm, int slot);
JSTAR_API bool jsrIsTuple(const JStarVM* vm, int slot);
JSTAR_API bool jsrIsBoolean(const JStarVM* vm, int slot);
JSTAR_API bool jsrIsHandle(const JStarVM* vm, int slot);
JSTAR_API bool jsrIsNull(const JStarVM* vm, int slot);
JSTAR_API bool jsrIsInstance(const JStarVM* vm, int slot);
JSTAR_API bool jsrIsTable(const JStarVM* vm, int slot);
JSTAR_API bool jsrIsFunction(const JStarVM* vm, int slot);
JSTAR_API bool jsrIsUserdata(const JStarVM* vm, int slot);

// These functions return true if the slot is of the given type, false otherwise
// leaving a TypeException on top of the stack with a message customized with `name`
JSTAR_API bool jsrCheckNumber(JStarVM* vm, int slot, const char* name);
JSTAR_API bool jsrCheckInt(JStarVM* vm, int slot, const char* name);
JSTAR_API bool jsrCheckString(JStarVM* vm, int slot, const char* name);
JSTAR_API bool jsrCheckList(JStarVM* vm, int slot, const char* name);
JSTAR_API bool jsrCheckTuple(JStarVM* vm, int slot, const char* name);
JSTAR_API bool jsrCheckBoolean(JStarVM* vm, int slot, const char* name);
JSTAR_API bool jsrCheckNull(JStarVM* vm, int slot, const char* name);
JSTAR_API bool jsrCheckInstance(JStarVM* vm, int slot, const char* name);
JSTAR_API bool jsrCheckHandle(JStarVM* vm, int slot, const char* name);
JSTAR_API bool jsrCheckTable(JStarVM* vm, int slot, const char* name);
JSTAR_API bool jsrCheckFunction(JStarVM* vm, int slot, const char* name);
JSTAR_API bool jsrCheckUserdata(JStarVM* vm, int slot, const char* name);

// Utility macro for checking a value type in the stack.
// In case of error it exits signaling the error.
//
// USAGE:
// ```c
// bool native_fun(JStarVM* vm) {
//     // Ensure the argument is a number, exiting with an exception if not
//     JSR_CHECK(Number, 1, "firstArg");
//     double firstArg = jsrGetNumber(vm, 1);
//     ...
//     jsrPushNull(vm);
//     return true;
// }
// ```
#define JSR_CHECK(type, slot, name) \
    if(!jsrCheck##type(vm, slot, name)) return false

// Check if the value at slot `slot` is an integer >= 0 and < max.
// Returns the number casted to size_t if true, SIZE_MAX if false
// leaving an exception on top of the stack.
JSTAR_API size_t jsrCheckIndex(JStarVM* vm, int slot, size_t max, const char* name);

// Check if the provided double `num` is an integer >= 0 and < max.
// Returns the number casted to size_t if true, SIZE_MAX if false
// leaving an exception on top of the stack.
JSTAR_API size_t jsrCheckIndexNum(JStarVM* vm, double num, size_t max);

// -----------------------------------------------------------------------------
// NATIVES AND NATIVE REGISTRATION
// -----------------------------------------------------------------------------

// Name under which constructors are stored
#define JSR_CONSTRUCT "@construct"

// Names under which operator overloads are stored, for use with e.g. `jsrCallMethod`.
// Operator methods are declared in J* using the operator itself (`fun +(o)`, `fun r+(o)`,
// `fun -()`, `fun [](i)`, ...), and are stored under names that aren't valid identifiers, so
// that they can't be accessed using the dot syntax.
#define JSR_METHOD_ADD    "+"
#define JSR_METHOD_SUB    "-"
#define JSR_METHOD_MUL    "*"
#define JSR_METHOD_DIV    "/"
#define JSR_METHOD_MOD    "%"
#define JSR_METHOD_POW    "^"
#define JSR_METHOD_BAND   "&"
#define JSR_METHOD_BOR    "|"
#define JSR_METHOD_XOR    "~"
#define JSR_METHOD_LSHIFT "<<"
#define JSR_METHOD_RSHIFT ">>"

// Reverse operators, called on the right operand when the left one doesn't overload the operator
#define JSR_METHOD_RADD    "r+"
#define JSR_METHOD_RSUB    "r-"
#define JSR_METHOD_RMUL    "r*"
#define JSR_METHOD_RDIV    "r/"
#define JSR_METHOD_RMOD    "r%"
#define JSR_METHOD_RPOW    "r^"
#define JSR_METHOD_RBAND   "r&"
#define JSR_METHOD_RBOR    "r|"
#define JSR_METHOD_RXOR    "r~"
#define JSR_METHOD_RLSHIFT "r<<"
#define JSR_METHOD_RRSHIFT "r>>"

// Unary operators
#define JSR_METHOD_NEG    "u-"
#define JSR_METHOD_INVERT "u~"
#define JSR_METHOD_LEN    "#"
#define JSR_METHOD_STRING "##"

// Comparison operators. `!=` is always computed as the negation of `==`
#define JSR_METHOD_EQ "=="
#define JSR_METHOD_LT "<"
#define JSR_METHOD_LE "<="
#define JSR_METHOD_GT ">"
#define JSR_METHOD_GE ">="

// Subscript operators
#define JSR_METHOD_GET "[]"
#define JSR_METHOD_SET "[]="

// The guaranteed stack space available in a native function call.
// Use jsrEnusreStack if you need more
#define JSTAR_MIN_NATIVE_STACK_SZ 20

// Utility macro for declaring/defining a native function
#define JSR_NATIVE(name) bool name(JStarVM* vm)

// Utility macro for raising an exception from a native function.
// It raises the exception and exits signaling the error.
//
// USAGE:
// ```c
// bool native_fun(JStarVM* vm) {
//     // Ensure the first argument is not null
//     if(jsrIsNull(vm, 1)) {
//         JSR_RAISE(vm, "InvalidArgException", "Argument must not be null");
//     }
//     ...
// }
// ```
#define JSR_RAISE(vm, cls, err, ...)           \
    do {                                       \
        jsrRaise(vm, cls, err, ##__VA_ARGS__); \
        return false;                          \
    } while(0)

// Ensure `needed` slots are available on the stack
JSTAR_API void jsrEnsureStack(JStarVM* vm, size_t needed);

// Returns `true` if the provided slot is valid, i.e. it doesn't overflow or underflow the native
// stack, false otherwise
JSTAR_API bool jsrValidateSlot(const JStarVM* vm, int slot);

// Returns `true` if the stack has space for one element, i.e. pushing one element will not overflow
// the native stack
JSTAR_API bool jsrValidateStack(const JStarVM* vm);

// J* native registry, used to associate names to c function
// pointers during native resolution after module import.
struct JStarNativeReg {
    enum { REG_METHOD, REG_FUNCTION, REG_SENTINEL } type;
    union {
        struct {
            const char* cls;
            const char* name;
            JStarNative meth;
        } method;
        struct {
            const char* name;
            JStarNative fun;
        } function;
    } as;
};

// Macros to simplify native registry creation
//
// USAGE:
// ```
// JStarNativeReg reg[] = {
//   JSR_REGFUNC(myFunction, my_c_function)
//   JSR_REGMETH(MyClass, myMethod, MyClass_my_c_method)
//   JSR_REGEND
// }
// ```
#define JSR_REGFUNC(name, func)      {REG_FUNCTION, {.function = {#name, func}}},
#define JSR_REGMETH(cls, name, meth) {REG_METHOD, {.method = {#cls, #name, meth}}},
#define JSR_REGEND                     \
    {                                  \
        REG_SENTINEL, {                \
            .function = { NULL, NULL } \
        }                              \
    }

// -----------------------------------------------------------------------------
// CODE COMPILATION
// -----------------------------------------------------------------------------

/*
 * The following functions are safe to call without initializing the runtime,
 * as they only deal in code compilation or disassembly
 */

// Compiles the provided source to bytecode, placing the result in `out`.
// JSR_SUCCESS will be returned if the compilation completed normally.
// In case of errors either JSR_SYNTAX_ERR or JSR_COMPILE_ERR will be returned. All errors will be
// forwarded to the error callback as well.
// The `path` argument is the file path that will passed to the error callback on errors.
//
// NOTE: The vm always compiles source code before execution, so using this function just to
// immediately call jsrEval on the result is useless and less efficient than directly calling
// jsrEvalString. Its intended use is to compile some code to later store it on file, send it over
// the network, etc...
JSTAR_API JStarResult jsrCompileCode(JStarVM* vm, const char* path, const char* src, size_t len,
                                     JStarBuffer* out);

// Disassembles the bytecode provided in `code` and prints it to stdout
// The `path` argument is the file path that will passed to the error callback on errors.
JSTAR_API JStarResult jsrDisassembleCode(JStarVM* vm, const char* path, const void* code,
                                         size_t len);

#endif
