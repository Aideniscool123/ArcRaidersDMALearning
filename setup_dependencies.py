import os
import urllib.request
import zipfile
import shutil
import subprocess
import sys

LIBS_DIR = "libs"
UNICORN_URL_7Z = "https://github.com/unicorn-engine/unicorn/releases/download/2.1.1/windows_msvc64_shared.7z"
UNICORN_URL_ZIP = "https://github.com/unicorn-engine/unicorn/releases/download/2.0.1/unicorn-2.0.1-win64.zip"
MEMPROCFS_URL = "https://github.com/ufrisk/MemProcFS/releases/download/v5.16/MemProcFS_files_and_binaries_v5.16.8-win_x64-20251211.zip"

def download_file(url, dest):
    print(f"Downloading {url} to {dest}...")
    try:
        urllib.request.urlretrieve(url, dest)
        print(f"Downloaded successfully.")
    except Exception as e:
        print(f"Error downloading {url}: {e}")
        if os.path.exists(dest):
            os.remove(dest)
        return False
    return True

def extract_zip(zip_path, extract_to):
    print(f"Extracting {zip_path} to {extract_to}...")
    try:
        with zipfile.ZipFile(zip_path, 'r') as zip_ref:
            zip_ref.extractall(extract_to)
        print("Extraction complete.")
    except Exception as e:
        print(f"Error extracting {zip_path}: {e}")
        return False
    return True

def setup_memprocfs():
    name = "MemProcFS"
    url = MEMPROCFS_URL
    zip_name = "MemProcFS.zip"
    target_dir_name = "MemProcFS"
    
    zip_path = os.path.join(LIBS_DIR, zip_name)
    target_dir = os.path.join(LIBS_DIR, target_dir_name)
    
    if os.path.exists(target_dir) and os.path.exists(os.path.join(target_dir, "vmm.dll")):
        print(f"{name} already setup in {target_dir}")
        return True

    if not os.path.exists(zip_path):
        if not download_file(url, zip_path):
            return False
            
    # Extract to a temp dir
    temp_extract_dir = os.path.join(LIBS_DIR, "temp_memprocfs")
    if os.path.exists(temp_extract_dir):
        shutil.rmtree(temp_extract_dir)
    os.makedirs(temp_extract_dir)
    
    if not extract_zip(zip_path, temp_extract_dir):
        return False
        
    # Check if it extracted into a subfolder or flat
    items = os.listdir(temp_extract_dir)
    if len(items) == 1 and os.path.isdir(os.path.join(temp_extract_dir, items[0])):
        source_dir = os.path.join(temp_extract_dir, items[0])
    else:
        source_dir = temp_extract_dir
        
    # Move to target_dir
    if os.path.exists(target_dir):
        shutil.rmtree(target_dir)
    shutil.move(source_dir, target_dir)
    
    if os.path.exists(temp_extract_dir):
        shutil.rmtree(temp_extract_dir)
        
    return True

def setup_unicorn():
    name = "Unicorn"
    target_dir_name = "unicorn"
    target_dir = os.path.join(LIBS_DIR, target_dir_name)
    
    if os.path.exists(target_dir) and os.path.exists(os.path.join(target_dir, "unicorn.dll")):
        print(f"{name} already setup in {target_dir}")
        return True

    # Try 2.0.1 zip first as it is easier to extract
    print("Attempting to download Unicorn 2.0.1 (zip)...")
    zip_name = "unicorn.zip"
    zip_path = os.path.join(LIBS_DIR, zip_name)
    
    if download_file(UNICORN_URL_ZIP, zip_path):
        if extract_zip(zip_path, LIBS_DIR):
             # Rename if needed
            for item in os.listdir(LIBS_DIR):
                if item.startswith("unicorn-") and os.path.isdir(os.path.join(LIBS_DIR, item)):
                    extracted_path = os.path.join(LIBS_DIR, item)
                    if extracted_path != target_dir:
                        print(f"Renaming {extracted_path} to {target_dir}")
                        if os.path.exists(target_dir):
                            shutil.rmtree(target_dir)
                        os.rename(extracted_path, target_dir)
                    return True
    
    print("Failed to setup Unicorn automatically. Please manually download Unicorn 2.1.1 (7z) or 2.0.1 (zip) and extract to libs/unicorn.")
    return False

def main():
    if not os.path.exists(LIBS_DIR):
        os.makedirs(LIBS_DIR)

    print("Setting up MemProcFS...")
    setup_memprocfs()

    print("Setting up Unicorn...")
    setup_unicorn()

    print("Dependencies setup complete.")

if __name__ == "__main__":
    main()
