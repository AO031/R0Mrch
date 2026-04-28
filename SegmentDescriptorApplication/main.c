#include <Windows.h>
#include <stdio.h>
#include <intrin.h>

#define DEVICE_NAME "\\\\.\\MySegmentDevice"
#define IOCTL_SEGMENT_DESCRIPTOR_DATA CTL_CODE(FILE_DEVICE_UNKNOWN,0x800,METHOD_BUFFERED,FILE_ANY_ACCESS)

#pragma pack(push, 1)
typedef struct _GDTR {
	USHORT Limit;
	ULONG Base;  
} GDTR,*PGDTR;
#pragma pack(pop)


int main() {
	GDTR gdtr = { 0 };
	HANDLE hDevice = NULL;
	PULONGLONG gdtBuffer = NULL;
	DWORD byteReturn = NULL;

	_sgdt(&gdtr);  
	printf("[W] Base->%08X Limit->%04X\n", gdtr.Base, gdtr.Limit);

	hDevice = CreateFileA(
		DEVICE_NAME,
		GENERIC_READ | GENERIC_WRITE,
		FILE_SHARE_READ,
		NULL,
		OPEN_EXISTING,
		FILE_ATTRIBUTE_NORMAL,
		NULL
	);
	if (hDevice == INVALID_HANDLE_VALUE) {
		printf("[E] CreateFileA Failed\n");
		return 1;
	}

	gdtBuffer = malloc(0x400 * sizeof(ULONGLONG));
	if (!gdtBuffer) {
		printf("[E] malloc Failed\n");
		goto ret;
	}

	if (!DeviceIoControl(
		hDevice,
		IOCTL_SEGMENT_DESCRIPTOR_DATA,
		&gdtr,
		sizeof(GDTR),
		gdtBuffer,
		0x400 * sizeof(ULONGLONG),
		&byteReturn,
		NULL
	)) {
		printf("[E] DeviceIoControl Failed\n");
		goto ret;
	}

	printf("==================================================================\n");
	printf("[W] gdtBuffer->%p\n", gdtBuffer);
	for (ULONG i = 0; i < byteReturn / 8; i++) {
		if (gdtBuffer[i]) printf("+%02X %llX\n", i * 8, gdtBuffer[i]);
	}
	
ret:
	if (hDevice) CloseHandle(hDevice);
	system("pause");
	return 0;
}
 