#include <ntifs.h>

// =========================================================================
// Struct Defintion
// =========================================================================
typedef struct _DEVICE_DATA{
	ULONG ioCode;
}DEVICE_DATA,*PDEVICE_DATA;

// =========================================================================
// Macro Defintion
// =========================================================================
#define MY_XXX_DEVICE_NAME


// =========================================================================
// Function Declaration
// =========================================================================
VOID DriverUnload(PDRIVER_OBJECT driverObj);
NTSTATUS DriverEntry(PDRIVER_OBJECT driverObj, PUNICODE_STRING regPath);


// =========================================================================
// Function Implement
// =========================================================================
VOID DriverUnload(PDRIVER_OBJECT driverObj) {

}

NTSTATUS DriverEntry(PDRIVER_OBJECT driverObj, PUNICODE_STRING regPath) {
	NTSTATUS st = STATUS_SUCCESS;

	driverObj->DriverUnload = DriverUnload;

	return st;
}