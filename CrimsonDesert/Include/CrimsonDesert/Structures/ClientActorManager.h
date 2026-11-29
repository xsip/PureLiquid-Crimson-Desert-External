#pragma once
#include <GlobalData/Include.h>
#include <LiquidHookEx/Include.h>

using namespace Globals;

namespace CrimsonDesert {
	class ClientNormalInGameActor;


	class ClientActorManager {
	private:
		class ClientActorManagerSlot {
		private:
			PROPERTY(pData, uintptr_t, 0x0);
		public:
			PROPERTY(m_iCount, int, 0x8);
			PROPERTY(m_iCapacity, int, 0xC);
			ClientNormalInGameActor* GetEntry(int actorIdx);
		};
		// concurrency issues with slots!!
		ClientActorManagerSlot* GetSlot(int slot);
		inline ClientNormalInGameActor* GetEntryFromSlot(int actorIdx, int slot) {

			if (slot < 0 || slot >= 8 || actorIdx < 0)
				return nullptr;

			return GetSlot(slot)->GetEntry(actorIdx);

		}
	public:
		typedef void* (*pMemcpy_t)(
			void* destination,
			const void* source,
			size_t num
			);

		typedef LPVOID(WINAPI* pVirtualAlloc_t)(
			LPVOID lpAddress,
			SIZE_T dwSize,
			DWORD flAllocationType,
			DWORD flProtect
			);

		typedef BOOL(WINAPI* pVirtualFree_t)(
			LPVOID lpAddress,
			SIZE_T dwSize,
			DWORD dwFreeType
			);


		struct ActerManagerUpdaterHkData : public LiquidHookEx::Detour::BaseHookData {
			void* list0x1D8;
			void* list0x1E8;
			void* list0x208;
			int list0x1D8Size;
			int list0x1E8Size;
			int list0x208Size;
			bool m_bResyncAllowed;
			bool m_bIsResyncing;
			pVirtualAlloc_t virtualAllocFn;
			pVirtualFree_t virtualFreeFn;
			pMemcpy_t memcpyFn;
		};
		static __int64 __fastcall hkActorManagerUpdater(ClientActorManager*,char);
		static void hkActorManagerUpdaterEnd();
		// 48 89 5C 24 ? 48 89 6C 24 ? 56 57 41 56 48 83 EC ? 48 8B F1 8B D2 48 8B 81 ? ? ? ? 48 8B 1C D0 48 85 DB 74 ? 48 8B CB E8 ? ? ? ? 84 C0 74 ? 40 B7 ? EB ? 40 32 FF 48 8D 2D ? ? ? ? 48 89 6C 24 ? 48 89 5C 24 ? 40 88 7C 24 ? C6 44 24 ? ? 48 C7 44 24 ? ? ? ? ? 4C 8D 35 ? ? ? ? 4C 89 74 24 ? C6 44 24 ? ? 40 84 FF 74 ? 48 8B CB
		static ClientActorManager* GetInstance();
		static bool HookUpdater();
		/*
		Get Actors without sync issues ( non slot method )
		First	a1 + 0x1D8 = Array	a1 + 0x1E0 = count 0x1E4 = Capacity
		Second	a1 + 0x1E8	....
		Third	a1 + 0x208	.....

		Reference: 48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 41 54 41 55 41 56 41 57 48 83 EC ? 44 0F B6 FA 48 8B D9
		Callsite pattern:  E8 ? ? ? ? 0F B6 97 ? ? ? ? 48 8B CF C7 05
		  v4 = *(_QWORD **)(a1 + 0x1D8);
  i = &v4[*(unsigned int *)(a1 + 0x1E0)];
		*/

	};
}