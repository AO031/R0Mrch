#pragma once
#include <ntifs.h>

// =========================================================================
// Macro Defintion
// =========================================================================
#define TARGET_PROCESS_ID 7840
#define TARGET_VIRTUAL_ADDRESS 0x400000

#define PHY_MASK			0xFFFFFF000ULL	
#define CR3_MASK			0xFFFFFFE0
#define PDPTI(va)			((((ULONG)va) >> 30) & 0x3)
#define PDI(va)				((((ULONG)va) >> 21) & 0x1FF)
#define PTI(va)				((((ULONG)va) >> 12) & 0x1FF)
#define PAGE_OFFSET(va)     (((ULONG)va) & 0xFFF)


// =========================================================================
// Function Declaration
// =========================================================================
// DriverFunction
NTSTATUS DriverEntry(PDRIVER_OBJECT driverObj, PUNICODE_STRING regPath);
VOID DriverUnload(PDRIVER_OBJECT driverObj);

// Read Function By Page Map 
NTSTATUS GetProcessCR3(HANDLE ProcessId, PVOID* cr3);
NTSTATUS PageMapRead(PVOID cr3, PVOID address, PVOID readRes, ULONG readSize);
NTSTATUS ReadPhysicalAddress(ULONGLONG phyAddress, PVOID buffer, SIZE_T size, SIZE_T* byteReturn);
