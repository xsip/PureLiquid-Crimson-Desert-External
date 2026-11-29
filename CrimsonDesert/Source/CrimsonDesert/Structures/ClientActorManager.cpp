#include <CrimsonDesert/Structures/ClientActorManager.h>
#include <GlobalData/Include.h>
#include <LiquidHookEx/Include.h>

#include <cstdint>
#include <cstddef>

using namespace Globals;

namespace CrimsonDesert {

	static void* g_pOriginalActorManagerUpdater = nullptr;
	static ClientActorManager::ActerManagerUpdaterHkData* g_pHookData = nullptr;

	LH_START(".actorManagerUpdater")

		__int64 __fastcall ClientActorManager::hkActorManagerUpdater(
			ClientActorManager* a1, char a2)
	{
		volatile ClientActorManager* va1 = a1;
		volatile char va2 = a2;

		volatile ClientActorManager::ActerManagerUpdaterHkData* data = g_pHookData;

		typedef uint32_t(__fastcall* UpdateActorManagerFn)(ClientActorManager* a1, char a2);
		volatile UpdateActorManagerFn original = (UpdateActorManagerFn)g_pOriginalActorManagerUpdater;

		auto res = original((ClientActorManager*)va1, (char)va2);

		if (data->m_bResyncAllowed) {
			data->m_bIsResyncing = true;

			if (data->list0x1D8 && data->list0x1D8Size) {
				data->virtualFreeFn((LPVOID)data->list0x1D8, data->list0x1D8Size * sizeof(uintptr_t), MEM_RELEASE);
			}
			if (data->list0x1E8 && data->list0x1E8Size) {
				data->virtualFreeFn((LPVOID)data->list0x1E8, data->list0x1E8Size * sizeof(uintptr_t), MEM_RELEASE);
			}
			if (data->list0x208 && data->list0x208Size) {
				data->virtualFreeFn((LPVOID)data->list0x208, data->list0x208Size * sizeof(uintptr_t), MEM_RELEASE);
			}


			data->list0x1D8Size = *reinterpret_cast<int*>(reinterpret_cast<uintptr_t>(va1) + 0x1E0);
			data->list0x1E8Size = *reinterpret_cast<int*>(reinterpret_cast<uintptr_t>(va1) + 0x1F0);
			data->list0x208Size = *reinterpret_cast<int*>(reinterpret_cast<uintptr_t>(va1) + 0x210);

			data->list0x1D8 = data->virtualAllocFn(nullptr, data->list0x1D8Size * sizeof(uintptr_t), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
			data->list0x1E8 = data->virtualAllocFn(nullptr, data->list0x1E8Size * sizeof(uintptr_t), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
			data->list0x208 = data->virtualAllocFn(nullptr, data->list0x208Size * sizeof(uintptr_t), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);


			data->memcpyFn(data->list0x1D8, *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(va1) + 0x1D8), data->list0x1D8Size);
			data->memcpyFn(data->list0x1E8, *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(va1) + 0x1E8), data->list0x1E8Size);
			data->memcpyFn(data->list0x208, *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(va1) + 0x208), data->list0x208Size);

			data->m_bResyncAllowed = false;
			data->m_bIsResyncing = false;
		}
		return res;
	}

	void ClientActorManager::hkActorManagerUpdaterEnd() {}
	LH_END()

	ClientNormalInGameActor* ClientActorManager::ClientActorManagerSlot::GetEntry(int actorIdx) {
		auto actorArray = pData;
		if (!actorArray || actorIdx >= m_iCount)
			return nullptr;
		return pProc->ReadDirect<ClientNormalInGameActor*>(reinterpret_cast<uintptr_t>(this) + (actorIdx * sizeof(uintptr_t)));
	}
	ClientActorManager::ClientActorManagerSlot* ClientActorManager::GetSlot(int slot)
    {
        return  pProc->ReadDirect<ClientActorManagerSlot*>(
            reinterpret_cast<uintptr_t>(this) + 0x2A8 + slot * 0x10
        );
    }

	ClientActorManager* ClientActorManager::GetInstance() {
		static ClientActorManager *pInst = nullptr;
		if (!pInst) {
			auto instr = pExeMod->ScanMemory("48 8D 0D ? ? ? ? E8 ? ? ? ? 48 8B D8 48 8B 4D");
			pInst = pProc->ReadDirect<ClientActorManager*>(pExeMod->ResolveRIP(
				instr,
				3,
				7
			));
		}
		return pInst;

	}
	bool ClientActorManager::HookUpdater()
	{
		pVirtualAlloc_t pVirtualAlloc =
			reinterpret_cast<pVirtualAlloc_t>(pProc->GetRemoteModule("kernel32.dll",false)->GetProcAddress("VirtualAlloc"));

		pVirtualFree_t pVirtualFree =
			reinterpret_cast<pVirtualFree_t>(pProc->GetRemoteModule("kernel32.dll", false)->GetProcAddress("VirtualFree"));

		pMemcpy_t pMemcpy =
			reinterpret_cast<pMemcpy_t>(pProc->GetRemoteModule("ucrtbase.dll", false)->GetProcAddress("memcpy"));

		return false;
	}
}