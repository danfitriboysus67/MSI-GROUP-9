import serial
import threading
import time
import matplotlib.pyplot as plt

PORT = "COM10"
BAUD_RATE = 9600

timestamps = []
temperatures = []
running = True
start_time = time.time()

def read_from_bluetooth(ser):
    global running
    while running:
        try:
            if ser.in_waiting > 0:
                line = ser.readline().decode("utf-8", errors="ignore").strip()
                if not line:
                    continue
                try:
                    temp = float(line)
                    elapsed = time.time() - start_time
                    timestamps.append(elapsed)
                    temperatures.append(temp)
                    print(f"[{elapsed:6.1f}s] Temperature: {temp:.2f} °C")
                except ValueError:
                    print(f"[CT-UNO] {line}")
        except serial.SerialException:
            print("Bluetooth connection lost.")
            running = False
            break


def main():
    global running
    print(f"Connecting to HC-05 on {PORT}...")
    try:
        ser = serial.Serial(PORT, BAUD_RATE, timeout=1)
        print(f"Connected! Click inside this console and type 'FAN ON', 'FAN OFF', or 'EXIT'.")
    except serial.SerialException as e:
        print(f"Could not open {PORT}: {e}")
        return

    reader_thread = threading.Thread(target=read_from_bluetooth, args=(ser,), daemon=True)
    reader_thread.start()

    try:
        while running:
            cmd = input().strip()
            if cmd.upper() == "EXIT":
                running = False
                break
            if cmd:
                ser.write((cmd + "\n").encode("utf-8"))
    except KeyboardInterrupt:
        running = False
    finally:
        ser.close()
        print("Serial connection closed.")

    if temperatures:
        plt.figure(figsize=(8, 4))
        plt.plot(timestamps, temperatures, marker="o", linestyle="-")
        plt.title("Remote Bluetooth Temperature Monitoring")
        plt.xlabel("Time (s)")
        plt.ylabel("Temperature (°C)")
        plt.grid(True)
        plt.tight_layout()
        plt.show()
    else:
        print("No temperature data recorded.")


if __name__ == "__main__":
    main()