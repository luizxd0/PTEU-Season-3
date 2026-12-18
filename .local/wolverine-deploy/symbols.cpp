#include <windows.h>
#include <dia2.h>
#include <cvconst.h>
#include <stdio.h>

using CreateClass = HRESULT (WINAPI *)(REFCLSID, REFIID, void **);

void Print(IDiaSymbol *item) {
    BSTR name = nullptr;
    DWORD address = 0, tag = 0, type = 0;
    LONG offset = 0;
    ULONGLONG length = 0;
    item->get_name(&name);
    item->get_symTag(&tag);
    item->get_relativeVirtualAddress(&address);
    item->get_offset(&offset);
    item->get_dataKind(&type);
    item->get_length(&length);
    wprintf(L"%ls tag=%lu rva=%08lx offset=%04lx length=%llx kind=%lu\n",
            name ? name : L"<anonymous>", tag, address, offset, length, type);
    SysFreeString(name);
}

int wmain(int argc, wchar_t **argv) {
    if (argc < 3) return 2;
    auto module = LoadLibraryW(L"C:\\tmp\\VSBuildTools\\DIA SDK\\bin\\amd64\\msdia140.dll");
    if (!module) return 3;
    const auto create = reinterpret_cast<CreateClass>(GetProcAddress(module, "DllGetClassObject"));
    if (!create) return 4;
    IClassFactory *factory = nullptr;
    IDiaDataSource *source = nullptr;
    IDiaSession *session = nullptr;
    IDiaSymbol *global = nullptr;
    HRESULT status = create(__uuidof(DiaSource), __uuidof(IClassFactory), reinterpret_cast<void **>(&factory));
    if (SUCCEEDED(status)) status = factory->CreateInstance(nullptr, __uuidof(IDiaDataSource), reinterpret_cast<void **>(&source));
    if (SUCCEEDED(status)) status = source->loadDataFromPdb(argv[1]);
    if (SUCCEEDED(status)) status = source->openSession(&session);
    if (SUCCEEDED(status)) status = session->get_globalScope(&global);
    if (FAILED(status)) {
        wprintf(L"DIA status %08lx\n", status);
        return 5;
    }
    GUID guid;
    DWORD age;
    global->get_guid(&guid);
    global->get_age(&age);
    wchar_t format[40];
    StringFromGUID2(guid, format, 40);
    wprintf(L"%ls age=%lu\n", format, age);
    for (int i = 2; i < argc; ++i) {
        const bool members = argv[i][0] == L'+';
        const wchar_t *query = argv[i] + members;
        IDiaEnumSymbols *list = nullptr;
        auto tag = members ? SymTagUDT : SymTagNull;
        if (global->findChildren(tag, query, nsfCaseSensitive, &list) == S_OK) {
            ULONG fetched;
            IDiaSymbol *item;
            while (list->Next(1, &item, &fetched) == S_OK && fetched == 1) {
                Print(item);
                if (members) {
                    IDiaEnumSymbols *fields = nullptr;
                    if (item->findChildren(SymTagData, nullptr, nsNone, &fields) == S_OK) {
                        IDiaSymbol *field;
                        while (fields->Next(1, &field, &fetched) == S_OK && fetched == 1) {
                            Print(field);
                            field->Release();
                        }
                        fields->Release();
                    }
                }
                item->Release();
            }
            list->Release();
        }
    }
    global->Release();
    session->Release();
    source->Release();
    factory->Release();
}
