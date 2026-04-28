#include "common.h"

// =========================================================================
// Function Implement
// =========================================================================
NTSTATUS ReadPhysicalAddress(ULONGLONG phyAddress, PVOID buffer, SIZE_T size, SIZE_T* byteReturn)
{
	MM_COPY_ADDRESS Read = { 0 };
	Read.PhysicalAddress.QuadPart = phyAddress;
	return MmCopyMemory(buffer, Read, size, MM_COPY_MEMORY_PHYSICAL, byteReturn);
}

VOID DriverUnload(PDRIVER_OBJECT driverObj) {

}

NTSTATUS GetProcessCR3(HANDLE processId, PVOID* cr3)
{
	NTSTATUS st = STATUS_SUCCESS;
	PEPROCESS processObj = NULL;
	PVOID tempCr3 = NULL;
	
	if (!processId || !cr3)
		return STATUS_INVALID_PARAMETER;

	st = PsLookupProcessByProcessId(processId, &processObj);
	if (!NT_SUCCESS(st)) {
		DbgPrint("[E] PsLookupProcessByProcessId Failed->%lX\n", st);
		goto ret;
	}

	tempCr3 = *(PVOID*)((PUCHAR)processObj + 0x18);
	if (!tempCr3) {
		DbgPrint("[E] Can't Read CR3\n");
		st = STATUS_INVALID_PARAMETER;
		goto ret;
	}

	*cr3 = tempCr3;

ret:
	return st;
}

NTSTATUS PageMapRead(PVOID cr3, PVOID address, PVOID readRes, ULONG readSize)
{
	NTSTATUS st = STATUS_SUCCESS;
	ULONGLONG tempPhyAddress = { 0 };
	ULONGLONG pdpte = { 0 };
	ULONGLONG pde = { 0 };
	ULONGLONG pte = { 0 };
	ULONG tempByteReturn = 0;
	ULONG index = 0;

	if (!cr3 || !address || !readRes || !readSize)
		return STATUS_INVALID_PARAMETER;

	// Get PDPTE
	tempPhyAddress = (ULONGLONG)cr3;
	if (!tempPhyAddress) return STATUS_UNSUCCESSFUL;
	tempPhyAddress &= CR3_MASK;
	index = PDPTI(address);
	tempPhyAddress += 8 * index;
	st = ReadPhysicalAddress(tempPhyAddress, &pdpte, 8, &tempByteReturn);
	if (!NT_SUCCESS(st) || tempByteReturn != 8) {
		st = STATUS_UNSUCCESSFUL;
		DbgPrint("[E] PDPTE ReadPhy Failed->0x%lX\n", st);
		goto ret;
	}

	// Get PDE
	tempPhyAddress = (ULONGLONG)pdpte;
	if (!tempPhyAddress) return STATUS_UNSUCCESSFUL;
	tempPhyAddress &= PHY_MASK;
	index = PDI(address);
	tempPhyAddress += 8 * index;
	st = ReadPhysicalAddress(tempPhyAddress, &pde, 8, &tempByteReturn);
	if (!NT_SUCCESS(st) || tempByteReturn != 8) {
		st = STATUS_UNSUCCESSFUL;
		DbgPrint("[E] PDE ReadPhy Failed->0x%lX\n", st);
		goto ret;
	}

	// Get PTE
	tempPhyAddress = (ULONGLONG)pde;
	if (!tempPhyAddress) return STATUS_UNSUCCESSFUL;
	tempPhyAddress &= PHY_MASK;
	index = PTI(address);
	tempPhyAddress += 8 * index;
	st = ReadPhysicalAddress(tempPhyAddress, &pte, 8, &tempByteReturn);
	if (!NT_SUCCESS(st) || tempByteReturn != 8) {
		st = STATUS_UNSUCCESSFUL;
		DbgPrint("[E] PTE ReadPhy Failed->0x%lX\n", st);
		goto ret;
	}

	// Get Phy
	tempPhyAddress = (ULONGLONG)pte;
	if (!tempPhyAddress) return STATUS_UNSUCCESSFUL;
	tempPhyAddress &= PHY_MASK;
	index = PAGE_OFFSET(address);
	tempPhyAddress += index;
	st = ReadPhysicalAddress(tempPhyAddress, readRes, readSize, &tempByteReturn);
	if (!NT_SUCCESS(st) || tempByteReturn != readSize) {
		st = STATUS_UNSUCCESSFUL;
		DbgPrint("[E] PHY ReadPhy Failed->0x%lX\n", st);
		goto ret;
	}
	
ret:
	return st;
}

NTSTATUS DriverEntry(PDRIVER_OBJECT driverObj, PUNICODE_STRING regPath) {
	NTSTATUS st = STATUS_SUCCESS;
	PVOID targetCR3 = NULL;
	UCHAR userPeHeader[0x10] = { 0 };

	driverObj->DriverUnload = DriverUnload;

	st = GetProcessCR3(TARGET_PROCESS_ID, &targetCR3);
	if (!NT_SUCCESS(st)) {
		DbgPrint("[E] GetProcessCR3 Failed->%lX\n", st);
		return st;
	}

	st = PageMapRead(targetCR3, (PVOID)TARGET_VIRTUAL_ADDRESS, userPeHeader, 0x10);
	if (!NT_SUCCESS(st)) {
		DbgPrint("[E] PageMapRead Failed->%lX\n", st);
		return st;
	}
	
	DbgBreakPoint();

	return st;
}