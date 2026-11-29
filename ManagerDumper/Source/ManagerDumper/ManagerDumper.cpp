#include <ManagerDumper/ManagerDumper.h>
#include <Windows.h>
#include <DbgHelp.h>
#include <cstdint>
#include <string>
#include <string_view>
#pragma comment(lib, "Dbghelp.lib")
#include <GlobalData/Include.h>
using namespace Globals;

#include <fstream>
#include <iomanip>
#include <string>
#include <unordered_set>
namespace CrimsonDesert {
    struct MSVC_RTTICompleteObjectLocator
    {
        uint32_t signature;         // 0x00
        uint32_t offset;            // 0x04
        uint32_t cdOffset;          // 0x08
        uint32_t pTypeDescriptor;   // 0x0C
        uint32_t pClassDescriptor;  // 0x10
        uint32_t pSelf;             // 0x14
    };

    std::string CustomDemangle(std::string_view name)
    {
        constexpr std::string_view prefix = ".?AV";
        constexpr std::string_view suffix = "@pa@@";

        if (!name.starts_with(prefix) || !name.ends_with(suffix))
            return std::string(name);

        auto className = name.substr(
            prefix.size(),
            name.size() - prefix.size() - suffix.size()
        );

        return std::string(className);
    }

    void ManagerDumper::CollectOffsets()
    {
        if (bOffsetsCollected)
            return;

        ForEachManager([](
            const std::string& className,
            uintptr_t pOffset,
            uintptr_t functionLocation)
            {
                ManagerDumper::managerOffsetMap.insert({ className, pOffset });
            });

        bOffsetsCollected = true;
    }

    void ManagerDumper::ForEachManager(
        const std::function<void(
            const std::string&,
            uintptr_t,
            uintptr_t
            )>& callback
    )
    {
        auto mgrFns = pExeMod->ScanMemoryMulti(
            "48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 48 83 EC ? 8B EA 48 8B F1 3B 51 ? 0F 83 ? ? ? ? 48 8B 49 ? E8 ? ? ? ? 84 C0 0F 84 ? ? ? ? 48 8D 3C 6D ? ? ? ? 48 03 FD 48 C1 E7 ? 48 03 7E ? 48 8B 46 ? 80 78 ? ? 0F 84 ? ? ? ? 80 78 ? ? 0F 85 ? ? ? ? 80 78 ? ? 0F 85 ? ? ? ? E8 ? ? ? ? 48 8B D8 48 89 44 24 ? C6 44 24 ? ? B8 ? ? ? ? F0 0F C1 43 ? FF C0 8B 4B ? C1 E9 ? 84 C9 75 ? 83 F8 ? 0F 94 C2 48 8B 03 48 8B CB FF 50 ? F7 43 ? ? ? ? ? 74 ? F0 FF 43 ? 48 8B 03 33 D2 48 8B CB FF 50 ? 90 48 83 7F ? ? 75 ? 44 0F B7 C5 48 8D 54 24 ? 48 8B CE E8 ? ? ? ? 83 38 ? 74 ? 33 FF EB ? E8 ? ? ? ? 48 05 ? ? ? ? 48 89 47 ? 48 8B 7F ? 48 8B 03 33 D2 48 8B CB FF 50 ? B8 ? ? ? ? F0 0F C1 43 ? 83 F8 ? 75 ? F7 43 ? ? ? ? ? 74 ? 48 8B 03 48 8B CB FF 50 ? F7 43 ? ? ? ? ? 74 ? F0 FF 4B ? 48 8B C7 EB ? 48 8B 47 ? EB ? 33 C0 48 8B 5C 24 ? 48 8B 6C 24 ? 48 8B 74 24 ? 48 83 C4 ? 5F C3"
        );


        auto callSiteResults = pExeMod->ScanMemoryMulti(
            "48 8B 0D ? ? ? ? E8 ? ? ? ?"
        );


        uintptr_t pBaseAddr = pExeMod->GetAddr();

        for (const auto& mgrFn : mgrFns) {


          
            uintptr_t pCallSite = 0;

            for (const auto& result : callSiteResults)
            {
                uintptr_t callAddr = reinterpret_cast<uintptr_t>(result) + 7;

                int32_t rel = pProc->ReadDirect<int32_t>(callAddr + 1);

                uintptr_t target = callAddr + 5 + rel;

                if (target == reinterpret_cast<uintptr_t>(mgrFn))
                {
                    pCallSite = reinterpret_cast<uintptr_t>(result);
                    break;
                }
            }

            if (!pCallSite)
                continue;

            auto pOffset = pExeMod->ResolveRIP(
                pCallSite,
                3,
                7
            ) - pBaseAddr;

            auto pInstAddr = pProc->ReadDirect<uintptr_t>(
                pOffset + pBaseAddr
            );

            if (!pInstAddr)
                continue;

            uintptr_t vtable = pProc->ReadDirect<uintptr_t>(pInstAddr);

            if (!vtable)
                continue;

            uintptr_t colAddress = pProc->ReadDirect<uintptr_t>(vtable - 0x8);

            if (!colAddress)
                continue;

            auto col = pProc->ReadDirect<MSVC_RTTICompleteObjectLocator>(
                colAddress
            );

            if (col.signature != 1 || !col.pTypeDescriptor || !col.pSelf)
                continue;

            uintptr_t imageBase = colAddress - col.pSelf;
            uintptr_t typeDescriptor = imageBase + col.pTypeDescriptor;

            char name[256]{};

            for (size_t i = 0; i < sizeof(name) - 1; ++i)
            {
                name[i] = pProc->ReadDirect<char>(
                    typeDescriptor + 0x10 + i
                );

                if (!name[i])
                    break;
            }

            if (!name[0])
                continue;


            callback(
                CustomDemangle(name),
                pOffset,
                reinterpret_cast<uintptr_t>(mgrFn) - pBaseAddr
            );

        }
    }
    void ManagerDumper::Dump() {
        ForEachManager([](const std::string& className, uintptr_t pOffset, uintptr_t functionLocation)
            {
                printf(
                    "Function: CrimsonDesert.exe + 0x%llX = %s loop (ctx: CrimsonDesert.exe + 0x%llX)\n",
                    functionLocation,
                    className.c_str(),
                    pOffset
                );
            });
    }

    void ManagerDumper::GenerateFunctionRenameList()
    {
        std::string outputDir = SOLUTION_DIR;

        std::ofstream mgrFnNameListFile(
            outputDir + "manager_function_names.txt"
        );

        if (!mgrFnNameListFile.is_open())
        {
            printf("Failed to create generated mgrFnNameListFile headers!\n");
            return;
        }


        std::ofstream mgrOffsetsListFile(
            outputDir + "manager_offset_names.txt"
        );

        if (!mgrOffsetsListFile.is_open())
        {
            printf("Failed to create generated mgrOffsetsListFile headers!\n");
            return;
        }

        ForEachManager([&mgrFnNameListFile,&mgrOffsetsListFile](
            const std::string& className,
            uintptr_t pOffset,
            uintptr_t functionLocation)
            {
                printf("FN: 0x%p %s_Get_Entry_\n", functionLocation, className.c_str());
                printf("Offset: 0x%p %sPtr\n", pOffset, className.c_str());
                mgrFnNameListFile
                    << "0x" << std::hex << std::uppercase << functionLocation << " "
                    << className << "_GetEntry_"
                    << std::dec << "\n";
                mgrOffsetsListFile
                    << "0x" << std::hex << std::uppercase << pOffset << " "
                    << className << "Ptr"
                    << std::dec << "\n";
            });

        mgrFnNameListFile.close();
        mgrOffsetsListFile.close();
    }

    uintptr_t ManagerDumper::GetOffsetFor(std::string managerName)
    {

        if (!bOffsetsCollected)
            CollectOffsets();

        return managerOffsetMap.contains(managerName) ? managerOffsetMap.at(managerName) : uintptr_t();
    }



}