// velosim_vpi_decls.h - IEEE 1364/1800 VPI types, constants and prototypes (declarations only).
// Safe to include from a separate host library: the definitions live in the model executable
// (velosim_verilated.hpp). Emitted by velosim_cc next to the model header as vpi_user.h / sv_vpi_user.h.
#pragma once
#include <stdint.h>
#include <stdarg.h>
#ifndef VPI_USER_H
#define VPI_USER_H
typedef int32_t PLI_INT32;
typedef uint32_t PLI_UINT32;
typedef char PLI_BYTE8;
typedef PLI_UINT32* vpiHandle;
#ifndef VPI_TIME
#define VPI_TIME
typedef struct t_vpi_time { PLI_INT32 type; PLI_UINT32 high, low; double real; } s_vpi_time, *p_vpi_time;
#endif
#ifndef VPI_VECVAL
#define VPI_VECVAL
typedef struct t_vpi_vecval { PLI_INT32 aval, bval; } s_vpi_vecval, *p_vpi_vecval;
#endif
struct t_vpi_strengthval;
typedef struct t_vpi_value {
    PLI_INT32 format;
    union { PLI_BYTE8* str; PLI_INT32 scalar; PLI_INT32 integer; double real; p_vpi_time time; p_vpi_vecval vector; struct t_vpi_strengthval* strength; PLI_BYTE8* misc; } value;
} s_vpi_value, *p_vpi_value;
typedef struct t_cb_data { PLI_INT32 reason; PLI_INT32 (*cb_rtn)(struct t_cb_data*); vpiHandle obj; p_vpi_time time; p_vpi_value value; PLI_INT32 index; PLI_BYTE8* user_data; } s_cb_data, *p_cb_data;
typedef struct t_vpi_error_info { PLI_INT32 state, level; PLI_BYTE8 *message, *product, *code, *file; PLI_INT32 line; } s_vpi_error_info, *p_vpi_error_info;
typedef struct t_vpi_vlog_info { PLI_INT32 argc; PLI_BYTE8** argv; PLI_BYTE8 *product, *version; } s_vpi_vlog_info, *p_vpi_vlog_info;
#define vpiType 1
#define vpiName 2
#define vpiFullName 3
#define vpiSize 4
#define vpiFile 5
#define vpiTopModule 7
#define vpiDefName 9
#define vpiTimeUnit 11
#define vpiTimePrecision 12
#define vpiDefFile 15
#define vpiScalar 17
#define vpiVector 18
#define vpiDirection 20
#define vpiSigned 65
#define vpiLeftRange 79
#define vpiLowConn 80
#define vpiRightRange 83
#define vpiRange 115
#define vpiRealVal 7
#define vpiStringVal 8
#define vpiInstance 612
#define vpiGenScope 134
#define vpiPackage 600
#define vpiRegArray 116
#define vpiNetArray 114
#define vpiIntegerVar 25
#define vpiRealVar 47
#define vpiStringVar 616
#define vpiAutomatic 50
#define vpiScope 84
#define vpiIterator 27
#define vpiMemory 29
#define vpiMemoryWord 30
#define vpiModule 32
#define vpiNamedBegin 33
#define vpiNet 36
#define vpiParameter 41
#define vpiPort 44
#define vpiReg 48
#define vpiCallback 107
#define vpiConstant 7
#define vpiConstType 720
#define vpiDecConst 1
#define vpiRealConst 2
#define vpiBinaryConst 3
#define vpiOctConst 4
#define vpiHexConst 5
#define vpiStringConst 6
#define vpiIntConst 7
#define vpiInput 1
#define vpiOutput 2
#define vpiInout 3
#define vpiNoDirection 5
#define vpiBinStrVal 1
#define vpiOctStrVal 2
#define vpiDecStrVal 3
#define vpiHexStrVal 4
#define vpiScalarVal 5
#define vpiIntVal 6
#define vpiVectorVal 9
#define vpiSuppressVal 13
#define vpiNoDelay 1
#define vpiInertialDelay 2
#define vpiForceFlag 5
#define vpiReleaseFlag 6
#define vpi0 0
#define vpi1 1
#define vpiZ 2
#define vpiX 3
#ifndef vpiScaledRealTime
#define vpiScaledRealTime 1
#endif
#ifndef vpiSimTime
#define vpiSimTime 2
#endif
#ifndef vpiSuppressTime
#define vpiSuppressTime 3
#endif
#define vpiRun 3
#define vpiError 3
#define vpiFinish 67
#define cbValueChange 1
#define cbReadWriteSynch 6
#define cbReadOnlySynch 7
#define cbNextSimTime 8
#define cbAfterDelay 9
#define cbStartOfSimulation 11
#define cbEndOfSimulation 12
#endif
#ifdef __cplusplus
extern "C" {
#endif
vpiHandle vpi_handle_by_name(PLI_BYTE8* name, vpiHandle scope);
vpiHandle vpi_handle_by_index(vpiHandle object, PLI_INT32 index);
vpiHandle vpi_handle(PLI_INT32 relation, vpiHandle object);
vpiHandle vpi_iterate(PLI_INT32 kind, vpiHandle scope);
vpiHandle vpi_scan(vpiHandle iterator);
PLI_INT32 vpi_free_object(vpiHandle object);
PLI_INT32 vpi_compare_objects(vpiHandle l, vpiHandle r);
PLI_INT32 vpi_get(PLI_INT32 prop, vpiHandle object);
PLI_BYTE8* vpi_get_str(PLI_INT32 prop, vpiHandle object);
void vpi_get_value(vpiHandle object, p_vpi_value value);
vpiHandle vpi_put_value(vpiHandle object, p_vpi_value value, p_vpi_time time, PLI_INT32 flags);
void vpi_get_time(vpiHandle object, p_vpi_time t);
vpiHandle vpi_register_cb(p_cb_data data);
PLI_INT32 vpi_remove_cb(vpiHandle object);
PLI_INT32 vpi_chk_error(p_vpi_error_info info);
PLI_INT32 vpi_control(PLI_INT32 operation, ...);
PLI_INT32 vpi_printf(PLI_BYTE8* fmt, ...);
PLI_INT32 vpi_get_vlog_info(p_vpi_vlog_info info);
#ifdef __cplusplus
}
#endif