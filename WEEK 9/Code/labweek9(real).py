import csv
import re
import time
from typing import Dict, List, Optional
import serial
import matplotlib.pyplot as plt

PORT = "COM5"
BAUD = 9600
CSV_FILE = "huskylens_accuracy_results.csv"
CHART_FILE = "huskylens_accuracy_chart.png"

COLOR_MAP = {
    "1": "Red",
    "2": "Green",
    "3": "Blue",
    "4": "Other (White LED)",
}

LIGHTING_MAP = {
    "1": "Normal Lab Light",
    "2": "Dim / Shadowed",
    "3": "Bright / Glare",
}

SAMPLE_PATTERN = re.compile(
    r"Sample\s+(\d+)/(\d+):\s+(PASS|WRONG ID|MISSED)\s+\(([^)]+)\)\s+\|\s+Latency:\s+(\d+)\s*ms"
)
BOX_PATTERN = re.compile(
    r"Avg Box \(WxH\)\s*:\s*([\d.]+)\s*x\s*([\d.]+)"
)


def connect_arduino(port: str, baud: int) -> serial.Serial:
    print(f"Connecting to Arduino Uno on {port} at {baud} baud...")
    ser = serial.Serial(port, baud, timeout=1.5)
    time.sleep(2.5)  # Allow Arduino Uno to reset

    start = time.time()
    while time.time() - start < 2.0:
        if ser.in_waiting:
            line = ser.readline().decode("utf-8", errors="ignore").strip()
            if line:
                print(f"[Arduino] {line}")
            if "Type 1" in line:
                break
    return ser


def run_test(ser: serial.Serial, color_id: str, lighting: str) -> Optional[Dict]:
    color_name = COLOR_MAP[color_id]
    is_white_test = (color_id == "4")

    # For Option 4 (Other/White LED), trigger Arduino's sampler with '1' and evaluate
    # "No RGB detection" (White LED ON) as PASS and any R/G/B trigger as FALSE RGB.
    arduino_cmd = "1" if is_white_test else color_id

    print("\n========================================================")
    print(f"TESTING: {color_name} | Lighting: {lighting}")
    print("Hold object steady...")
    print("========================================================")

    ser.reset_input_buffer()
    ser.write(arduino_cmd.encode("utf-8"))

    correct = 0
    wrong = 0
    missed = 0
    white_led_frames = 0
    latencies: List[int] = []
    avg_w, avg_h = 0.0, 0.0

    test_started = False
    deadline = time.time() + 15.0

    while time.time() < deadline:
        raw = ser.readline().decode("utf-8", errors="ignore").strip()
        if not raw:
            continue

        if "TESTING ACCURACY FOR ID" in raw:
            test_started = True
            continue

        if not test_started:
            continue

        m_sample = SAMPLE_PATTERN.search(raw)
        if m_sample:
            idx, total_str, outcome, detail, lat_str = m_sample.groups()
            lat = int(lat_str)
            latencies.append(lat)

            # Determine which physical LED is lit on the Arduino
            if outcome == "MISSED":
                led_on = "WHITE"
                white_led_frames += 1
            elif outcome == "PASS":
                led_on = detail.strip().upper()
            else:
                led_on = detail.replace("Got ", "").strip().upper()

            if is_white_test:
                # Non-RGB target: PASS when White LED lights up (no RGB detected)
                if led_on == "WHITE":
                    correct += 1
                    status = "PASS (Not R/G/B)"
                else:
                    wrong += 1
                    status = f"FALSE RGB (Got {led_on})"
            else:
                # RGB target: PASS when matching ID is detected
                if outcome == "PASS":
                    correct += 1
                    status = f"PASS ({led_on})"
                elif outcome == "WRONG ID":
                    wrong += 1
                    status = f"WRONG ID (Got {led_on})"
                else:
                    missed += 1
                    status = "MISSED (Not R/G/B)"

            print(
                f"Sample {idx:>2}/{total_str}: {status:<24} | "
                f"LED ON: {led_on:<5} | Latency: {lat} ms"
            )
            continue

        m_box = BOX_PATTERN.search(raw)
        if m_box and not is_white_test:
            avg_w = float(m_box.group(1))
            avg_h = float(m_box.group(2))

        if set(raw) == {"-"} and len(raw) >= 20:
            break

    total = correct + wrong + missed
    if total == 0:
        print("No test samples received. Check Arduino wiring and try again.")
        return None

    accuracy = (correct / total) * 100.0
    avg_latency = sum(latencies) / len(latencies)
    expected_led = "WHITE" if is_white_test else color_name.upper()

    result = {
        "Color": color_name,
        "Expected_LED": expected_led,
        "Lighting": lighting,
        "Correct": correct,
        "Wrong_ID": wrong,
        "Missed": missed,
        "White_LED_Frames": white_led_frames,
        "Total_Samples": total,
        "Accuracy_Pct": round(accuracy, 2),
        "Avg_Latency_ms": round(avg_latency, 2),
        "Avg_Box_WxH": "N/A" if is_white_test else f"{avg_w:.1f} x {avg_h:.1f}",
    }

    print("--------------------------------------------------------")
    print(
        f"[SUMMARY] {color_name} | {lighting}\n"
        f"  Accuracy         : {result['Accuracy_Pct']}% ({correct}/{total})\n"
        f"  Expected LED     : {expected_led} | White LED Frames: {white_led_frames}/{total}\n"
        f"  Avg Latency      : {result['Avg_Latency_ms']} ms | Avg Box: {result['Avg_Box_WxH']}"
    )
    print("--------------------------------------------------------\n")
    return result


def save_csv(results: List[Dict], filename: str) -> None:
    if not results:
        return
    fieldnames = list(results[0].keys())
    with open(filename, mode="w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=fieldnames)
        writer.writeheader()
        writer.writerows(results)
    print(f"Saved {len(results)} test runs to '{filename}'.")


def plot_results(results: List[Dict], filename: str) -> None:
    if not results:
        print("No data to plot yet.")
        return

    latest = {}
    lightings = []
    for r in results:
        if r["Lighting"] not in lightings:
            lightings.append(r["Lighting"])
        latest[(r["Lighting"], r["Color"])] = r

    categories = ["Red", "Green", "Blue", "Other (White LED)"]
    bar_styles = {
        "Red":               {"color": "#d9534f", "edgecolor": "#a94442"},
        "Green":             {"color": "#5cb85c", "edgecolor": "#3c763d"},
        "Blue":              {"color": "#428bca", "edgecolor": "#2b669a"},
        "Other (White LED)": {"color": "#f5f5f5", "edgecolor": "#333333"},
    }

    x = list(range(len(lightings)))
    width = 0.2

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(13, 5))

    # Subplot 1: Accuracy (%)
    for idx, cat in enumerate(categories):
        offsets = [pos + (idx - 1.5) * width for pos in x]
        acc_vals = [
            latest.get((light, cat), {}).get("Accuracy_Pct", 0.0)
            for light in lightings
        ]
        bars = ax1.bar(
            offsets,
            acc_vals,
            width,
            label=cat,
            color=bar_styles[cat]["color"],
            edgecolor=bar_styles[cat]["edgecolor"],
            linewidth=1.0,
        )
        for bar, val in zip(bars, acc_vals):
            if val > 0:
                ax1.text(
                    bar.get_x() + bar.get_width() / 2,
                    val + 1.5,
                    f"{val:.0f}%",
                    ha="center",
                    va="bottom",
                    fontsize=8,
                )

    ax1.set_title("HuskyLens Color Detection & White LED Fallback Accuracy")
    ax1.set_ylabel("Accuracy (%)")
    ax1.set_ylim(0, 115)
    ax1.set_xticks(x)
    ax1.set_xticklabels(lightings, rotation=10)
    ax1.grid(axis="y", linestyle="--", alpha=0.5)
    ax1.legend()

    # Subplot 2: Average Latency (ms)
    for idx, cat in enumerate(categories):
        offsets = [pos + (idx - 1.5) * width for pos in x]
        lat_vals = [
            latest.get((light, cat), {}).get("Avg_Latency_ms", 0.0)
            for light in lightings
        ]
        bars = ax2.bar(
            offsets,
            lat_vals,
            width,
            label=cat,
            color=bar_styles[cat]["color"],
            edgecolor=bar_styles[cat]["edgecolor"],
            linewidth=1.0,
        )
        for bar, val in zip(bars, lat_vals):
            if val > 0:
                ax2.text(
                    bar.get_x() + bar.get_width() / 2,
                    val + 0.5,
                    f"{val:.1f}",
                    ha="center",
                    va="bottom",
                    fontsize=8,
                )

    ax2.set_title("Average UART Response Latency")
    ax2.set_ylabel("Latency (ms)")
    ax2.set_xticks(x)
    ax2.set_xticklabels(lightings, rotation=10)
    ax2.grid(axis="y", linestyle="--", alpha=0.5)
    ax2.legend()

    plt.tight_layout()
    plt.savefig(filename, dpi=300)
    print(f"Chart saved to '{filename}'.")
    plt.show()


def main():
    results: List[Dict] = []
    ser = connect_arduino(PORT, BAUD)

    try:
        while True:
            print("========== HUSKYLENS BENCHMARK MENU ==========")
            print("Select Lighting Condition:")
            print("  1 = Normal Lab Light")
            print("  2 = Dim / Shadowed")
            print("  3 = Bright / Glare")
            print("  p = Save CSV & Plot Bar Charts")
            print("  q = Save & Quit")
            light_choice = input("Choice: ").strip().lower()

            if light_choice == "q":
                break
            if light_choice == "p":
                save_csv(results, CSV_FILE)
                plot_results(results, CHART_FILE)
                continue

            lighting = LIGHTING_MAP.get(light_choice, light_choice)

            color_choice = input(
                "Hold object steady -> Enter Target "
                "(1=Red, 2=Green, 3=Blue, 4=Other/White LED): "
            ).strip()
            if color_choice not in COLOR_MAP:
                print("Invalid choice. Enter 1, 2, 3, or 4.\n")
                continue

            run_data = run_test(ser, color_choice, lighting)
            if run_data:
                results.append(run_data)
                save_csv(results, CSV_FILE)

    except KeyboardInterrupt:
        print("\nStopped by user.")
    finally:
        save_csv(results, CSV_FILE)
        ser.close()
        print("Serial port closed.")


if __name__ == "__main__":
    main()