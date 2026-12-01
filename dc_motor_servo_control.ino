/**
 * DCモータ 2段階アプローチ角度フィードバック制御プログラム
 * 
 * 動作概要:
 * 1. 高速アプローチ: 目標角度の ±3.0度 付近までP制御で素早く移動
 * 2. 微調整モード  : ±3.0度 以内に入ったら、微弱なパルス駆動（寸動）で徐々に目標へすり合わせ
 * 3. 完全停止      : ±0.5度 以内に収まったら停止（ハンチング・オーバーシュート防止）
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

// --- 2段階制御パラメータ ---
double targetAngle = 125.0;      // 目標角度 [deg]
double targetPosition = 512;     // 目標値 [0-1023]

double Kp = 1.2;                 // 通常移動時の比例ゲイン
const double APPROACH_DEG = 3.0; // 微調整モードに切り替える範囲 (±3.0度)
const double FINAL_TOL_DEG = 0.5;// 最終的な停止許容誤差 (±0.5度以内なら完全停止)
const int FINE_PWM = 45;         // 微調整時の弱いパワー (寸動駆動用)

void setup() {
  pinMode(enA, OUTPUT);
  pinMode(in1, OUTPUT);
  pinMode(in2, OUTPUT);
  
  // 初期位置を安全な中央値に設定
  targetAngle = MAX_ANGLE / 2.0;
  targetPosition = mapFloat(targetAngle, 0, MAX_ANGLE, POT_MIN, POT_MAX);
  
  Serial.begin(9600);
  Serial.print("Enter target angle (0 - ");
  Serial.print(MAX_ANGLE);
  Serial.println(" deg):");
}

// 小数点対応のmap関数（1度未満の精密な位置決め用）
double mapFloat(double x, double in_min, double in_max, double out_min, double out_max) {
  return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}

// ノイズ除去のための移動平均フィルタ（15回サンプリングの平均を返す）
int readSmoothPot() {
  long sum = 0;
  for (int i = 0; i < 15; i++) {
    sum += analogRead(potPin);
    delayMicroseconds(200);
  }
  return sum / 15;
}

void loop() {
  // 1. シリアル通信から目標角度(deg)を受信（小数点入力対応）
  if (Serial.available() > 0) {
    String inputStr = Serial.readStringUntil('\n');
    inputStr.trim();
    
    if (inputStr.length() > 0) {
      double inputDeg = inputStr.toFloat();
      if (inputDeg >= 0.0 && inputDeg <= MAX_ANGLE) {
        targetAngle = inputDeg;
        targetPosition = mapFloat(targetAngle, 0.0, MAX_ANGLE, POT_MIN, POT_MAX);
        targetPosition = constrain(targetPosition, POT_MIN, POT_MAX);
        
        Serial.print("New Target: ");
        Serial.print(targetAngle, 1);
        Serial.println(" deg");
      } else {
        Serial.println("Error: Out of range!");
      }
    }
  }

  // 2. 現在の位置と角度(小数点含む)を計算
  int currentPosition = readSmoothPot();
  double constrainedPos = constrain(currentPosition, POT_MIN, POT_MAX);
  double currentAngle = mapFloat(constrainedPos, POT_MIN, POT_MAX, 0.0, MAX_ANGLE);

  // 3. 目標角度とのズレ（deg）を計算
  double angleError = targetAngle - currentAngle;
  double absAngleError = abs(angleError);

  // 4. ズレの大きさに応じた3段階の動作制御
  if (absAngleError <= FINAL_TOL_DEG) {
    // 【フェーズ3：完全停止】目標の ±0.5度 以内に収まったら停止
    stopMotor();
    
  } else if (absAngleError <= APPROACH_DEG) {
    // 【フェーズ2：微調整モード】目標の ±3.0度 以内に入ったら、パルス駆動で徐々に合わせる
    setDirection(angleError);
    analogWrite(enA, FINE_PWM);
    delay(15);       // 短時間だけ微弱通電（寸動）
    stopMotor();     // 一旦ブレーキをかけて行き過ぎを防止
    delay(30);       // センサー値の安定待ち
    
  } else {
    // 【フェーズ1：通常アプローチ】±3.0度 より遠くにいるときは通常のP制御で移動
    double posError = targetPosition - currentPosition;
    int motorSpeed = abs(posError) * Kp;
    if (motorSpeed > 255) motorSpeed = 255;
    if (motorSpeed < 60)  motorSpeed = 60;

    setDirection(angleError);
    analogWrite(enA, motorSpeed);
  }

  // 5. ステータスログの出力（200ms間隔）
  static unsigned long lastLog = 0;
  if (millis() - lastLog > 200) {
    Serial.print("Target: "); Serial.print(targetAngle, 1); Serial.print(" deg");
    Serial.print(" | Current: "); Serial.print(currentAngle, 1); Serial.print(" deg");
    Serial.print(" | Diff: "); Serial.print(angleError, 1); Serial.println(" deg");
    lastLog = millis();
  }
}

// 回転方向をセットする関数
void setDirection(double error) {
  if (error > 0) {
    digitalWrite(in1, HIGH);
    digitalWrite(in2, LOW);
  } else {
    digitalWrite(in1, LOW);
    digitalWrite(in2, HIGH);
  }
}

// モータ停止処理
void stopMotor() {
  digitalWrite(in1, LOW);
  digitalWrite(in2, LOW);
  analogWrite(enA, 0);
}
