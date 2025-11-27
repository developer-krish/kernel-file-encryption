import time
import os
import matplotlib.pyplot as plt

# Configuration
NORMAL_DIR = "/home/vboxuser/"  # A regular folder
SECRET_DIR = "/home/vboxuser/secret_folder" # Your secure folder
FILE_SIZE_MB = 50

def write_test(directory, label):
    filename = os.path.join(directory, "bench_test.tmp")
    data = os.urandom(1024 * 1024) # 1MB of random data
    
    start_time = time.time()
    with open(filename, "wb") as f:
        for _ in range(FILE_SIZE_MB):
            f.write(data)
    end_time = time.time()
    
    # Clean up
    if os.path.exists(filename):
        os.remove(filename)
        
    return end_time - start_time

def run_benchmark():
    print(f"Benchmarking Write Speed ({FILE_SIZE_MB} MB)...")
    
    # 1. Test Normal Speed
    print("Testing Normal Directory...")
    t_normal = write_test(NORMAL_DIR, "Normal")
    print(f"Normal Time: {t_normal:.2f}s")

    # 2. Test Encrypted Speed
    print("Testing Secure Directory...")
    t_secure = write_test(SECRET_DIR, "Secure")
    print(f"Secure Time: {t_secure:.2f}s")

    # 3. Plot Results
    labels = ['Normal (No Enc)', 'Secure (AES-256)']
    times = [t_normal, t_secure]
    colors = ['gray', 'green']

    plt.bar(labels, times, color=colors)
    plt.ylabel('Time (Seconds)')
    plt.title(f'Write Performance Cost ({FILE_SIZE_MB} MB File)')
    plt.show()

if __name__ == "__main__":
    run_benchmark()
