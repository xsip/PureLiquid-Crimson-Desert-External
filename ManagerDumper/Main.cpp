#include <ManagerDumper/Include.h>

namespace Globals {
    LiquidHookEx::Process* pProc = nullptr;
    LiquidHookEx::RemoteModule* pExeMod = nullptr;
}
using namespace Globals;
int main() {
    SetConsoleTitle("PureLiquid Crimson Desert ManagerDumper ");
    Sleep(500);
    LiquidHookEx::INIT("CrimsonDesert.exe");
    pProc = LiquidHookEx::proc;

    pExeMod = pProc->GetRemoteModule("CrimsonDesert.exe");
    printf("pExeMod: 0x%p\n", pExeMod->GetAddr());
    // printf("ServerTransformSyncActorComponent::update: 0x%p\n", pExeMod->ScanMemory("48 8B C4 48 89 58 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D 68 ? 48 81 EC ? ? ? ? C5 F8 29 70 ? C5 F8 29 78 ? C5 78 29 40 ? 4C 8B E2 4C 8B F1"));
    printf("ServerTransformSyncActorComponent::update: 0x%p\n", pExeMod->ScanMemory("48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 41 54 41 55 41 56 41 57 48 83 EC ? 44 0F B6 FA 48 8B D9"));
    system("pause");
    CrimsonDesert::ManagerDumper::GenerateFunctionRenameList();
    system("pause");
    return 1;
}