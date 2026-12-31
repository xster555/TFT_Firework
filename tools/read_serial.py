import serial, sys, time

port = sys.argv[1] if len(sys.argv) > 1 else "COM3"
dur = float(sys.argv[2]) if len(sys.argv) > 2 else 12.0

s = serial.Serial(port, 115200, timeout=0.2)
# try to reset the board by toggling DTR/RTS (ESP32-S3 USB-Serial-JTAG)
try:
    s.dtr = False
    s.rts = True
    time.sleep(0.15)
    s.rts = False
except Exception as e:
    print("reset toggle failed:", e)

t0 = time.time()
while time.time() - t0 < dur:
    data = s.read(4096)
    if data:
        sys.stdout.write(data.decode("utf-8", "replace"))
        sys.stdout.flush()
s.close()
