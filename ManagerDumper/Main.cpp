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

    CrimsonDesert::ManagerDumper::GenerateFunctionRenameList();
    system("pause");
    return 1;
}