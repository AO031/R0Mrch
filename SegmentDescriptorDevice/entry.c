#include <ntifs.h>
#include <ntstrsafe.h>

#define CPU_COUNT 4
#define DEVICE_NAME L"\\Device\\MySegmentDevice"
#define SYMBOLIC_LINK_NAME L"\\??\\MySegmentDevice"

#define IOCTL_SEGMENT_DESCRIPTOR_DATA CTL_CODE(FILE_DEVICE_UNKNOWN,0x800,METHOD_BUFFERED,FILE_ANY_ACCESS)

#pragma pack(push, 1)
typedef struct _GDTR {
	USHORT Limit;
	ULONG Base;
} GDTR, * PGDTR;
#pragma pack(pop)


NTSTATUS DriverEntry(PDRIVER_OBJECT driverObj, PUNICODE_STRING regPath);
VOID DriverUnload(PDRIVER_OBJECT driverObj);

NTSTATUS DispatchCreate(DEVICE_OBJECT* deviceObj, IRP* irp);
NTSTATUS DispatchClose(DEVICE_OBJECT* deviceObj, IRP* irp);
NTSTATUS DispatchDeviceControl(DEVICE_OBJECT* deviceObj, IRP* irp);

NTSTATUS HandleSegmentRegister(PVOID ioBuffer, ULONG inputLength, ULONG outputLength, PULONG byteReturn);

VOID DriverUnload(PDRIVER_OBJECT driverObj) {
	UNICODE_STRING uniSymName;
	RtlInitUnicodeString(&uniSymName, SYMBOLIC_LINK_NAME);
	IoDeleteSymbolicLink(&uniSymName);

	if (driverObj->DeviceObject) {
		IoDeleteDevice(driverObj->DeviceObject);
	}
}

NTSTATUS DriverEntry(PDRIVER_OBJECT driverObj, PUNICODE_STRING regPath) {
	NTSTATUS st = STATUS_SUCCESS;
	PDEVICE_OBJECT deviceObj = NULL;
	UNICODE_STRING uniSymName = { 0 };
	UNICODE_STRING uniDevName = { 0 };


	st = RtlUnicodeStringInit(&uniDevName, DEVICE_NAME);
	if (!NT_SUCCESS(st)) {
		DbgPrint("[E] RtlUnicodeStringInit Failed->%lX\n", st);
		return st;
	}

	st = IoCreateDevice(
		driverObj,
		0,
		&uniDevName,
		FILE_DEVICE_UNKNOWN,
		FILE_DEVICE_SECURE_OPEN,
		FALSE,
		&deviceObj
	);
	if (!NT_SUCCESS(st)) {
		DbgPrint("[E] IoCreateDevice Failed->%lX\n", st);
		return st;
	}

	st = RtlUnicodeStringInit(&uniSymName, SYMBOLIC_LINK_NAME);
	if (!NT_SUCCESS(st)) {
		DbgPrint("[E] RtlUnicodeStringInit Failed->%lX\n", st);
		IoDeleteDevice(deviceObj);
		return st;
	}

	st = RtlUnicodeStringInit(&uniDevName, DEVICE_NAME);
	if (!NT_SUCCESS(st)) {
		DbgPrint("[E] RtlUnicodeStringInit Failed->%lX\n", st);
		IoDeleteDevice(deviceObj);
		return st;
	}

	st = IoCreateSymbolicLink(&uniSymName, &uniDevName);
	if (!NT_SUCCESS(st)) {
		DbgPrint("[E] IoCreateSymbolicLink Failed->%lX\n", st);
		IoDeleteDevice(deviceObj);
		return st;
	}

	driverObj->MajorFunction[IRP_MJ_CREATE] = DispatchCreate;
	driverObj->MajorFunction[IRP_MJ_CLOSE] = DispatchClose;
	driverObj->MajorFunction[IRP_MJ_DEVICE_CONTROL] = DispatchDeviceControl;

	driverObj->DriverUnload = DriverUnload;

	return st;
}

NTSTATUS DispatchCreate(DEVICE_OBJECT* deviceObj, IRP* irp) {
	irp->IoStatus.Status = STATUS_SUCCESS;
	irp->IoStatus.Information = 0;
	
	IoCompleteRequest(irp, IO_NO_INCREMENT);

	return STATUS_SUCCESS;
}

NTSTATUS DispatchClose(DEVICE_OBJECT* deviceObj, IRP* irp) {
	irp->IoStatus.Status = STATUS_SUCCESS;
	irp->IoStatus.Information = 0;

	IoCompleteRequest(irp, IO_NO_INCREMENT);

	return STATUS_SUCCESS;
}

NTSTATUS DispatchDeviceControl(DEVICE_OBJECT* deviceObj, IRP* irp) {
	NTSTATUS st = STATUS_SUCCESS;
	PIO_STACK_LOCATION irpStack = NULL;
	ULONG inputLength = 0;
	ULONG outputLength = 0;
	ULONG ioControlCode = 0;
	ULONG byteReturn = 0;
	PVOID ioBuffer = NULL;

	ioBuffer = irp->AssociatedIrp.SystemBuffer;

	irpStack = IoGetCurrentIrpStackLocation(irp);
	inputLength = irpStack->Parameters.DeviceIoControl.InputBufferLength;
	outputLength = irpStack->Parameters.DeviceIoControl.OutputBufferLength;
	ioControlCode = irpStack->Parameters.DeviceIoControl.IoControlCode;

	switch (ioControlCode) {
	case IOCTL_SEGMENT_DESCRIPTOR_DATA: {
		st = HandleSegmentRegister(ioBuffer, inputLength, outputLength, &byteReturn);
		break;
	}
	default:
		DbgPrint("[E] Invalid IoControlCode->0x%08X\n", ioControlCode);
		st = STATUS_INVALID_DEVICE_REQUEST;
		byteReturn = 0;
		break;
	}
	
	irp->IoStatus.Status = st;
	irp->IoStatus.Information = byteReturn;

	IoCompleteRequest(irp, IO_NO_INCREMENT);

	return st;
}

NTSTATUS HandleSegmentRegister(PVOID ioBuffer, ULONG inputLength, ULONG outputLength, PULONG byteReturn) {
	NTSTATUS st = STATUS_SUCCESS;
	PGDTR userGdtr = (PGDTR)ioBuffer;
	GDTR cpuGdtr[CPU_COUNT] = { 0 };
	GDTR* tempGdtr = NULL;
	BOOLEAN isTrueCpu = FALSE;
	KAFFINITY targetAffinity = 0;
	USHORT gdtLimit = 0;
	ULONG gdtBase = 0;

	if (inputLength != sizeof(GDTR)) {
		st = STATUS_INFO_LENGTH_MISMATCH;
		return st;
	}
	
	for (ULONG i = 0; i < KeQueryActiveProcessorCount(NULL); i++) {
		targetAffinity = 1 << i;
		KeSetSystemAffinityThread(targetAffinity); 
		
		tempGdtr = &cpuGdtr[i];
		__asm {
			mov eax, tempGdtr
			sgdt fword ptr[eax]
		}

		DbgPrint("[CPU %lu] GDT Base: 0x%08X, Limit: 0x%04X\n",
			KeGetCurrentProcessorNumber(), tempGdtr->Base, tempGdtr->Limit);

		if (memcmp(userGdtr, tempGdtr, sizeof(GDTR)) == 0) isTrueCpu = TRUE;

		KeRevertToUserAffinityThread();
	}

	if (isTrueCpu) {
		gdtBase = userGdtr->Base;
		gdtLimit = userGdtr->Limit;
		if (outputLength < (ULONG)gdtLimit + 1) {
			st = STATUS_BUFFER_TOO_SMALL;
		}
		else {
			RtlCopyMemory(ioBuffer, (PVOID)gdtBase, gdtLimit + 1);
		}
		*byteReturn = gdtLimit + 1;
	}
	else {
		st = STATUS_NOT_FOUND;
		*byteReturn = 0;
	}

	return st;
}