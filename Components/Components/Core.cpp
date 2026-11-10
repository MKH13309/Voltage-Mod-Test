#include "Core.hpp"
#include "../Includes.hpp"
using namespace nlohmann;

CoreComponent::CoreComponent() : Component("Core", "Initializes globals, components, and modules.")
{
	OnCreate();
}

CoreComponent::~CoreComponent()
{
	OnDestroy();
}

void CoreComponent::OnCreate()
{
	MainThread = nullptr;
}

void CoreComponent::OnDestroy() {
	//Instances.SendWebHookMessage(Events.playerid + "Just Crashed.");
}

void CoreComponent::InitializeThread()
{
	MainThread = CreateThread(nullptr, 0, reinterpret_cast<LPTHREAD_START_ROUTINE>(InitializeGlobals), nullptr, 0, nullptr);
}

bool CoreComponent::AreGlobalsValid()
{
	static bool alreadyChecked = false;
	static bool globalsValid = false;

	if (!alreadyChecked)
	{
		bool globalsvalid = (AreGObjectsValid() && AreGNamesValid());

		if (globalsvalid)
		{
			globalsValid = true;
		}
		else
		{
			globalsValid = false;
		}

		alreadyChecked = true;
	}

	return globalsValid;
}

namespace {
constexpr uint32_t supportedTimestamp = 0x6AE62EEA;
constexpr uint32_t supportedImageSize = 0x2712000;
constexpr size_t objectsFromNames = 0x48;
constexpr size_t processEventSlot = 67;

bool Readable(const void* address, size_t bytes)
{
    MEMORY_BASIC_INFORMATION region{};
    if (!address || !VirtualQuery(address, &region, sizeof(region))) return false;
    if (region.State != MEM_COMMIT || (region.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
    auto start = reinterpret_cast<uintptr_t>(address);
    auto end = reinterpret_cast<uintptr_t>(region.BaseAddress) + region.RegionSize;
    return start <= end && bytes <= end - start;
}

template<class T>
bool ValidGlobalArray(const TArray<T>& array)
{
    return array.size() >= 10000 && array.size() <= array.capacity() && array.capacity() < 4000000
        && Readable(array.data(), size_t(array.size()) * sizeof(T));
}

bool ResolveGameGlobals()
{
    auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (!Readable(dos, sizeof(*dos)) || dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
    auto pe = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    if (!Readable(pe, sizeof(*pe)) || pe->Signature != IMAGE_NT_SIGNATURE
        || pe->FileHeader.TimeDateStamp != supportedTimestamp
        || pe->OptionalHeader.SizeOfImage != supportedImageSize) return false;

    TArray<FNameEntry*>* names = nullptr;
    TArray<UObject*>* objects = nullptr;
    auto section = IMAGE_FIRST_SECTION(pe);
    for (unsigned int i = 0; i < pe->FileHeader.NumberOfSections; ++i, ++section)
    {
        if (memcmp(section->Name, ".data", 5) != 0) continue;
        auto start = base + section->VirtualAddress;
        for (size_t offset = 0; offset + objectsFromNames + sizeof(TArray<UObject*>) <= section->Misc.VirtualSize; offset += 8)
        {
            auto candidateNames = reinterpret_cast<TArray<FNameEntry*>*>(start + offset);
            auto candidateObjects = reinterpret_cast<TArray<UObject*>*>(start + offset + objectsFromNames);
            if (!Readable(candidateNames, objectsFromNames + sizeof(*candidateObjects))
                || !ValidGlobalArray(*candidateNames) || !ValidGlobalArray(*candidateObjects)) continue;
            auto firstName = candidateNames->at(0);
            if (!Readable(firstName, sizeof(*firstName)) || wmemcmp(firstName->Name, L"None", 5) != 0) continue;
            if (names) return false;
            names = candidateNames;
            objects = candidateObjects;
        }
    }
    if (!names) return false;
    GNames = names;
    GObjects = objects;
    return true;
}
}

void CoreComponent::InitializeGlobals(HMODULE hModule)
{
    if (hModule) DisableThreadLibraryCalls(hModule);
    for (const auto* directory : {"Voltage/Logs", "Voltage/Plugins", "Voltage/TAS",
         "Voltage/Textures/Banners", "Voltage/Textures/Balls", "Voltage/Textures/Ads",
         "Voltage/Textures/Decals", "Voltage/Textures/Wheels", "Voltage/Textures/Toppers",
         "Voltage/Textures/Antennas"})
        std::filesystem::create_directories(directory);
    Console.Initialize("Voltage\\Logs\\", "Voltage", "Voltage V3 Offline (F9 opens the menu)");

    if (!ResolveGameGlobals() || !AreGlobalsValid())
    {
        Console.Error("[Core] Unsupported Rocket League executable or globals unavailable.");
        return;
    }
    Core.localPlayer = Instances.GetInstanceOf<UGFxData_LocalPlayer_TA>();
    if (!Core.localPlayer || !Core.localPlayer->Player || !Core.localPlayer->Player->SaveGameManager)
    {
        Console.Error("[Core] Open the offline main menu before loading Voltage.");
        return;
    }
    Core.saveData = Core.localPlayer->Player->SaveGameManager->SaveData;
    if (!Core.saveData) Core.saveData = Instances.GetInstanceOf<USaveData_TA>();
    if (!Core.saveData)
    {
        Console.Error("[Core] Local save data is unavailable.");
        return;
    }

    const auto executable = std::filesystem::path([] {
        wchar_t path[32768]{};
        GetModuleFileNameW(nullptr, path, 32768);
        return std::wstring(path);
    }());
    Events.platform = executable.wstring().find(L"steamapps") == std::wstring::npos ? 2 : 1;
    Events.gfxshell = Instances.GetInstanceOf<UGFxShell_TA>();
    Events.netid = Core.localPlayer->PlayerID;
    Events.MOTD = "Voltage V3 Offline";
    Events.serversidedtitles = false;
    Events.dopaidcustomtitle = false;
    auto objectClass = UObject::StaticClass();
    if (!objectClass)
    {
        Console.Error("[Core] UObject class is unavailable.");
        return;
    }
    auto vtable = reinterpret_cast<void**>(objectClass->VfTableObject.Dummy);
    if (!Readable(vtable, sizeof(void*) * (processEventSlot + 1)))
    {
        Console.Error("[Core] ProcessEvent table is unavailable.");
        return;
    }
    EventsComponent::AttachDetour(reinterpret_cast<ProcessEventType>(vtable[processEventSlot]));
    Instances.Initialize();
    Manager.Initialize();
    Events.Initialize();
    Events.isauthed = true;
    Console.Write("[Core] Voltage initialized.");
}

bool CoreComponent::AreGObjectsValid()
{
	if (GObjects
		&& UObject::GObjObjects()->size() > 0
		&& UObject::GObjObjects()->capacity() >= UObject::GObjObjects()->size())
	{
		return true;
	}

	return false;
}

bool CoreComponent::AreGNamesValid()
{
	if (GNames
		&& FName::Names()->size() > 0
		&& FName::Names()->capacity() >= FName::Names()->size())
	{
		return true;
	}

	return false;
}

class CoreComponent Core {};
