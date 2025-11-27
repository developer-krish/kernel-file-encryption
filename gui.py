import tkinter as tk
from tkinter import messagebox
import subprocess
import os
import ttkbootstrap as ttk
from ttkbootstrap.constants import *
from tkinter import filedialog

# --- SYSTEM FUNCTIONS ---

def check_status():
    """Checks if module is loaded and updates UI."""
    try:
        script_path = os.path.abspath("control.sh")
        result = subprocess.run([script_path, 'get'], capture_output=True, text=True)
        
        if result.returncode == 0:
            # Success: Module is loaded
            current_path = result.stdout.strip().split('\n')[-1]
            path_var.set(current_path)
            status_var.set("Status: 🔒 SECURE (Module Loaded)")
            status_label.config(bootstyle="success")
            btn_enable.config(state="disabled")
            btn_disable.config(state="normal")
        else:
            # Fail: Module not loaded
            path_var.set("System Unprotected")
            status_var.set("Status: 🔓 UNPROTECTED (Module Unloaded)")
            status_label.config(bootstyle="danger")
            btn_enable.config(state="normal")
            btn_disable.config(state="disabled")
            
    except FileNotFoundError:
        messagebox.showerror("Error", "control.sh not found!")

def enable_module():
    """Loads the kernel module."""
    target = path_var.get() 
    
    if not target or not os.path.isdir(target):
        messagebox.showwarning("Error", "Please select a valid folder first.")
        return

    try:
        script_path = os.path.abspath("control.sh")
        command = f"pkexec {script_path} set \"{target}\""
        subprocess.run(command, shell=True, check=True)
        messagebox.showinfo("Success", "Encryption ENABLED.")
        check_status()
    except subprocess.CalledProcessError:
        messagebox.showerror("Error", "Failed to load module.")

def disable_module():
    """Unloads the kernel module."""
    try:
        script_path = os.path.abspath("control.sh")
        command = f"pkexec {script_path} unload"
        subprocess.run(command, shell=True, check=True)
        messagebox.showinfo("Success", "Encryption DISABLED.")
        check_status()
    except subprocess.CalledProcessError:
        messagebox.showerror("Error", "Failed to unload module.")

def browse_folder():
    d = filedialog.askdirectory()
    if d: path_var.set(d)

# --- FILE FUNCTIONS ---

def save_file():
    """Creates/Overwrites a file with current text content."""
    folder = path_var.get()
    filename = filename_var.get()
    content = text_area.get("1.0", tk.END).strip()

    if "Unprotected" in folder:
        messagebox.showwarning("Wait!", "Please ENABLE encryption first to select a folder.")
        return

    if not filename:
        messagebox.showwarning("Missing Info", "Please enter a filename.")
        return

    full_path = os.path.join(folder, filename)

    try:
        with open(full_path, "w") as f:
            f.write(content)
        
        # Clear fields after successful save
        filename_var.set("")
        text_area.delete("1.0", tk.END)

        messagebox.showinfo("Saved", f"File saved to:\n{full_path}")
    except Exception as e:
        messagebox.showerror("Error", str(e))

def read_file():
    """Reads a file and displays it (Decrypts if module is loaded!)."""
    folder = path_var.get()
    initial = folder if os.path.isdir(folder) else "/"
    
    filepath = filedialog.askopenfilename(initialdir=initial, title="Select a file to read")
    if not filepath: return

    try:
        # Set the filename box to match
        filename_var.set(os.path.basename(filepath))
        
        # Read file (using replace to handle encrypted garbage characters)
        with open(filepath, "r", encoding="utf-8", errors="replace") as f:
            content = f.read()
        
        # Display content - clear first to avoid appending
        text_area.delete("1.0", tk.END)
        text_area.insert("1.0", content)
        
    except Exception as e:
        messagebox.showerror("Read Error", str(e))


# --- GUI LAYOUT ---
root = ttk.Window(themename="superhero")
root.title("🛡️ Parshuram Encryption Lab")
root.geometry("800x600") # Adjusted height since we removed tabs

# Header
header = ttk.Frame(root, padding=20)
header.pack(fill="x")
ttk.Label(header, text="Kernel Encryption Lab", font=("Helvetica", 24, "bold"), bootstyle="info").pack()
status_var = tk.StringVar(value="Checking...")
status_label = ttk.Label(header, textvariable=status_var, font=("Arial", 14, "bold"), bootstyle="secondary")
status_label.pack(pady=5)

# --- CONTROL PANEL ---
frame_ctrl = ttk.Labelframe(root, text=" 1. System Control ", padding=15)
frame_ctrl.pack(fill="x", padx=20, pady=5)

path_row = ttk.Frame(frame_ctrl)
path_row.pack(fill="x", pady=5)
path_var = tk.StringVar(value="/home/vboxuser/secret_folder")
ttk.Entry(path_row, textvariable=path_var).pack(side="left", fill="x", expand=True, padx=(0, 5))
ttk.Button(path_row, text="📂 Browse", command=browse_folder, bootstyle="secondary-outline").pack(side="right")

btn_row = ttk.Frame(frame_ctrl)
btn_row.pack(fill="x", pady=10)
btn_enable = ttk.Button(btn_row, text="🔒 ENABLE PROTECTION", command=enable_module, bootstyle="success", width=20)
btn_enable.pack(side="left", padx=20)
btn_disable = ttk.Button(btn_row, text="🔓 DISABLE PROTECTION", command=disable_module, bootstyle="danger", width=20)
btn_disable.pack(side="right", padx=20)


# --- WORKBENCH ---
frame_work = ttk.Labelframe(root, text=" 2. File Workbench ", padding=15)
frame_work.pack(fill="both", expand=True, padx=20, pady=20)

# Toolbar
tool_row = ttk.Frame(frame_work)
tool_row.pack(fill="x", pady=5)
ttk.Label(tool_row, text="Filename:").pack(side="left")
filename_var = tk.StringVar()
ttk.Entry(tool_row, textvariable=filename_var).pack(side="left", fill="x", expand=True, padx=10)
ttk.Button(tool_row, text="📖 Read File", command=read_file, bootstyle="info").pack(side="right")
ttk.Button(tool_row, text="💾 Save File", command=save_file, bootstyle="warning").pack(side="right", padx=5)

# Text Area
text_area = tk.Text(frame_work, font=("Consolas", 11), height=15)
text_area.pack(fill="both", expand=True, pady=10)


# Start
check_status()
root.mainloop()
