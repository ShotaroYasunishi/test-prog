/**
 * DCモータ 角度フィードバック制御（サーボ化）プログラム
 * 
 * 使用ハードウェア:
 * - Arduino Mega 2560 R3
 * - L298N モータドライバーモジュール
 * - DCギヤードモータ (Nidec DMN29BM-001 / DC 12V)
 * - ポテンショメータ (角度フィードバック用)
 */

// --- ピン配置の定義 ---
const int potPin = A0;  // ポテンショメータ アナログ入力
const int enA = 9;      // L298N ENA (PWM速度制御)
const int in1 = 7;      // L298N IN1 (回転方向制御)
const int in2 = 8;      // L298N IN2 (回転方向制御)

// --- ポテンショメータの有効範囲と角度設定 ---
const int POT_MIN = 50;      // 値が変化する最小値 (ソフトリミット下限)
const int POT_MAX = 980;     // 値が変化する最大値 (ソフトリミット上限)
const int MAX_ANGLE = 250;   // 有効範囲に対応する最大回転角度 [deg]

// --- P制御（比例制御）パラメータ ---
double targetAngle = 125.0;  // 目標角度 [deg]
double targetPosition = 512; // 目標値 [0-1023]
double Kp = 1.2;             // 比例ゲイン (ハンチングする場合は下げる)
int deadband = 12;           // 不感帯 (目標付近の停止許容範囲)

void setup() {
  pinMode(enA, OUTPUT);
  pinMode(in1, OUTPUT);
  pinMode(in2, OUTPUT);
  
  // 初期位置を安全な中央値に設定
  targetAngle = MAX_ANGLE / 2.0;
  targetPosition = map(targetAngle, 0, MAX_ANGLE, POT_MIN, POT_MAX);
  
  Serial.begin(9600);
  Serial.print("Enter target angle (0 - ");
  Serial.print(MAX_ANGLE);
  Serial.println(" deg):");
}

// ノイズ除去のための移動平均フィルタ（10回サンプリングの平均を返す）
int readSmoothPot() {
  long sum = 0;
  for (int i = 0; i < 10; i++) {
    sum += analogRead(potPin);
    delayMicroseconds(200);
  }
  return sum / 10;
}

void loop() {
  // 1. シリアル通信から目標角度(deg)を受信
  if (Serial.available() > 0) {
    String inputStr = Serial.readStringUntil('\n');
    inputStr.trim();
    
    if (inputStr.length() > 0) {
      int inputDeg = inputStr.toInt();
      if (inputDeg >= 0 && inputDeg <= MAX_ANGLE) {
        targetAngle = inputDeg;
        targetPosition = map(targetAngle, 0, MAX_ANGLE, POT_MIN, POT_MAX);
        targetPosition = constrain(targetPosition, POT_MIN, POT_MAX);
        
        Serial.print("New Target: ");
        Serial.print(targetAngle);
        Serial.println(" deg");
      } else {
        Serial.println("Error: Out of range!");
      }
    }
  }

  // 2. 現在の角度を読み取り（ノイズフィルタ適用）
  int currentPosition = readSmoothPot();
  int constrainedPos = constrain(currentPosition, POT_MIN, POT_MAX);
  int currentAngle = map(constrainedPos, POT_MIN, POT_MAX, 0, MAX_ANGLE);

  // 3. 目標との偏差を計算
  int error = targetPosition - currentPosition;

  // 4. 不感帯判定およびP制御によるモータ駆動
  if (abs(error) <= deadband) {
    stopMotor();
  } else {
    int motorSpeed = abs(error) * Kp;
    if (motorSpeed > 255) motorSpeed = 255;
    if (motorSpeed < 50)  motorSpeed = 50; // 最小駆動PWMの確保

    if (error > 0) {
      digitalWrite(in1, HIGH);
      digitalWrite(in2, LOW);
    } else {
      digitalWrite(in1, LOW);
      digitalWrite(in2, HIGH);
    }
    analogWrite(enA, motorSpeed);
  }

  // 5. ステータスログの出力（200ms間隔）
  static unsigned long lastLog = 0;
  if (millis() - lastLog > 200) {
    Serial.print("Target: "); Serial.print(targetAngle); Serial.print(" deg");
    Serial.print(" | Current: "); Serial.print(currentAngle); Serial.print(" deg");
    Serial.print(" (Raw: "); Serial.print(currentPosition); Serial.println(")");
    lastLog = millis();
  }
}

// モータ停止処理
void stopMotor() {
  digitalWrite(in1, LOW);
  digitalWrite(in2, LOW);
  analogWrite(enA, 0);
}
