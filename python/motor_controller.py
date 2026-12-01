import serial
import time
import threading

# ==========================================
# 設定項目（環境に合わせて書き換えてください）
# ==========================================
SERIAL_PORT = 'COM3'  # Arduinoが接続されているポート (Mac例: '/dev/cu.usbmodem1101')
BAUD_RATE = 9600      # Arduino側の Serial.begin(9600) と合わせる

def read_from_arduino(ser):
    """Arduinoから送られてくる現在の角度ログを常に受信して表示するスレッド"""
    while ser.is_open:
        try:
            if ser.in_waiting > 0:
                line = ser.readline().decode('utf-8', errors='ignore').strip()
                if line:
                    print(f"\r[Arduino] {line}\n目標角度を入力 (qで終了) > ", end="")
        except Exception:
            break
        time.sleep(0.05)

def main():
    print(f"{SERIAL_PORT} に接続しています...")
    try:
        ser = serial.Serial(SERIAL_PORT, BAUD_RATE, timeout=1)
        time.sleep(2)  # Arduinoの接続リセット完了まで2秒待機
        print("接続完了！目標角度(deg)を入力してください。")
    except serial.SerialException as e:
        print(f"エラー: ポート {SERIAL_PORT} を開けません。Arduino IDEのシリアルモニタを閉じてから再実行してください。\n詳細: {e}")
        return

    # 受信専用スレッドをバックグラウンドで開始
    thread = threading.Thread(target=read_from_arduino, args=(ser,), daemon=True)
    thread.start()

    try:
        while True:
            user_input = input("目標角度を入力 (qで終了) > ").strip()
            
            if user_input.lower() == 'q':
                print("終了します。")
                break
            
            # 数値かどうかチェックしてArduinoへ送信（末尾に改行 '\n' をつける）
            try:
                angle = float(user_input)
                command = f"{angle}\n"
                ser.write(command.encode('utf-8'))
            except ValueError:
                print("数値を入力してください（例: 90 または 135.5）")
                
    except KeyboardInterrupt:
        print("\n強制終了しました。")
    finally:
        ser.close()

if __name__ == "__main__":
    main()
