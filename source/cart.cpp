#include "cart.h"
#include <iostream>
#include <fstream>
#include <windows.h>

char runtime_path_buffer[MAX_PATH];
uint8_t cartridge_data[MAX_CART_SIZE];
uint8_t boot_rom[BOOT_ROM_SIZE];
bool cartridge_loaded = false;
bool boot_rom_loaded = false;

cart_header_struct* cart_header = (cart_header_struct*)(cartridge_data + 0x100);

bool get_runtime_path()
{
    size_t len = sizeof(runtime_path_buffer);
    //int bytes = GetModuleFileNameA(NULL, runtime_path_buffer, len);
    //return bytes ? bytes : -1;
    GetCurrentDirectoryA(MAX_PATH, runtime_path_buffer);
    return true;
}

bool cart_open_file()
{
    if (!get_runtime_path())
        return false;

    char filename[MAX_PATH];

    OPENFILENAMEA ofn;
    ZeroMemory(&filename, sizeof(filename));
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = NULL;  // If you have a window to center over, put its HANDLE here
    ofn.lpstrFilter = "GB ROM Files\0*.gb\0Any File\0*.*\0";
    ofn.lpstrFile = filename;
    ofn.lpstrInitialDir = runtime_path_buffer;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = "Select a ROM file, yo!";
    ofn.Flags = OFN_DONTADDTORECENT | OFN_FILEMUSTEXIST;

    if (GetOpenFileNameA(&ofn))
    {
        //std::cout << "You chose the file \"" << filename << "\"\n";
        cart_load(filename);
        return true;
    }
    return false;
}

bool cart_load(const char* filename)
{
    std::streampos size;
    std::ifstream file(filename, std::ios::in | std::ios::binary | std::ios::ate);
    if (file.is_open())
    {
        size = file.tellg();
        file.seekg(0, std::ios::beg);
        file.read((char*)cartridge_data, MAX_CART_SIZE);
        file.close();
        printf("ROM %s loaded, size: %lli bytes\n", filename, std::streamoff(size));
        return true;
    }
    printf("Failed to load file %s\n", filename);
    return false;
}

bool cart_load_boot_rom(const char* filename)
{
    std::streampos size;
    std::ifstream file(filename, std::ios::in | std::ios::binary | std::ios::ate);
    if (file.is_open())
    {
        size = file.tellg();
        file.seekg(0, std::ios::beg);
        file.read((char*)boot_rom, BOOT_ROM_SIZE);
        file.close();
        printf("Boot ROM %s loaded, size: %lli bytes\n", filename, std::streamoff(size));
        return true;
    }
    printf("Failed to load boot ROM %s\n", filename);
    return false;
}

void cart_print_info()
{
    printf("Entry point: %.2X%.2X%.2X%.2X\n", cart_header->entry_point[0], cart_header->entry_point[1], cart_header->entry_point[2], cart_header->entry_point[3]);
    printf("Title: %s\n", cart_header->title);
    printf("CGB Flag: %.2X\n", cart_header->cgb_flag);
    printf("New Licensee code: %.2X%.2X\n", cart_header->new_licensee_code[0], cart_header->new_licensee_code[1]);
    printf("SGB Flag: %.2X\n", cart_header->sgb_flag);
    printf("Type: %.2X\n", cart_header->cartridge_type);
    printf("ROM Size: %.2X\n", cart_header->rom_size);
    printf("RAM Size: %.2X\n", cart_header->ram_size);
    printf("Destination code: %.2X\n", cart_header->destination_code);
    printf("Old Licensee code: %.2X\n", cart_header->old_licensee_code);
    printf("Version: %.2X\n", cart_header->mask_rom_version_number);
    printf("Header Checksum: %.2X\n", cart_header->header_checksum);
    printf("Global Checksum: %.2X%.2X\n", cart_header->global_checksum_hi, cart_header->global_checksum_lo);
}
