/* ------------------------------------------------------------
   Détection gaz (MQ-2) + Buzzer + KY-009 (LED RGB)
   - MQ-2 (AO→A0, VCC→5V, GND→GND)
   - Buzzer actif ( +→D8, −→GND )
   - KY-009 : R→D7, G→D6, B→D5 (B non utilisé), −(COM)→GND

   Comportement :
   - Pas de gaz : LED verte ON, buzzer OFF
   - Gaz détecté : LED rouge CLIGNOTE, buzzer ON
   ------------------------------------------------------------ */

const int PIN_MQ    = A0;
const int PIN_BUZ   = 8;
const int PIN_LED_R = 7;
const int PIN_LED_G = 6;
const int PIN_LED_B = 5;   // non utilisé ici

// -------- Réglages --------
int   SEUIL         = 400;   // seuil par défaut (0..1023)
const int WARMUP_S  = 30;    // préchauffage MQ-2 (secondes)
const int N_SAMPLES = 8;     // lissage par moyenne
const int BLINK_MS  = 150;   // vitesse clignotement rouge

// Si ton KY-009 est "anode commune", mets false.
const bool COMMON_CATHODE = true;

// ---- Variables internes ----
int   buf[N_SAMPLES];
int   idx = 0;
bool  ledToggle = false;
unsigned long tBlink = 0;

void setup() {
  pinMode(PIN_BUZ, OUTPUT);
  pinMode(PIN_LED_R, OUTPUT);
  pinMode(PIN_LED_G, OUTPUT);
  pinMode(PIN_LED_B, OUTPUT);

  offBuzzer();
  setColor(false, false, false);

  Serial.begin(9600);
  Serial.setTimeout(50);   // lecture commandes série plus robuste

  // Init lissage
  for (int i = 0; i < N_SAMPLES; i++) buf[i] = analogRead(PIN_MQ);

  Serial.println(F("Prechauffage du MQ-2..."));
  compteARebours(WARMUP_S);
  Serial.println(F("Pret. Tapez s=XXX pour regler le seuil (ex: s=420)."));
  aideConsole();
}

void loop() {
  // Lecture + lissage
  int v = analogRead(PIN_MQ);
  buf[idx] = v; idx = (idx + 1) % N_SAMPLES;
  int vm = moyenne(buf, N_SAMPLES);

  // Etat
  bool alerte = (vm > SEUIL);

  // Log
  Serial.print(F("MQ2="));   Serial.print(v);
  Serial.print(F("  moy="));  Serial.print(vm);
  Serial.print(F("  seuil="));Serial.print(SEUIL);
  Serial.print(F("  etat=")); Serial.println(alerte ? "ALERTE" : "OK");

  if (alerte) {
    onBuzzer();
    // rouge clignote, vert OFF
    if (millis() - tBlink >= BLINK_MS) {
      ledToggle = !ledToggle;
      tBlink = millis();
    }
    setColor(ledToggle, false, false);
  } else {
    offBuzzer();
    // vert ON, rouge OFF
    setColor(false, true, false);
    ledToggle = false;
  }

  lireCommandesSerie();
  delay(80);
}

/* ------------------ Utilitaires ------------------ */

int moyenne(int *t, int n) {
  long s = 0; for (int i = 0; i < n; i++) s += t[i];
  return (int)(s / n);
}

void compteARebours(int s) {
  unsigned long start = millis();
  while ((millis() - start) / 1000UL < (unsigned long)s) {
    int r = s - (int)((millis() - start) / 1000UL);
    Serial.print(F("... ")); Serial.print(r); Serial.println(F(" s"));
    delay(1000);
  }
}

void setColor(bool r, bool g, bool b) {
  // COMMON_CATHODE : HIGH=ON, LOW=OFF
  // COMMON_ANODE   : LOW=ON,  HIGH=OFF
  if (COMMON_CATHODE) {
    digitalWrite(PIN_LED_R, r ? HIGH : LOW);
    digitalWrite(PIN_LED_G, g ? HIGH : LOW);
    digitalWrite(PIN_LED_B, b ? HIGH : LOW);
  } else {
    digitalWrite(PIN_LED_R, r ? LOW : HIGH);
    digitalWrite(PIN_LED_G, g ? LOW : HIGH);
    digitalWrite(PIN_LED_B, b ? LOW : HIGH);
  }
}

void onBuzzer()  { digitalWrite(PIN_BUZ, HIGH); }
void offBuzzer() { digitalWrite(PIN_BUZ, LOW);  }

void aideConsole() {
  Serial.println(F("\nCommandes (Moniteur Serie 9600 bauds) :"));
  Serial.println(F("  s=XXX  -> fixe le seuil (1..1023)"));
  Serial.println(F("  ?      -> re-affiche l'aide\n"));
}

// Lecture robuste : accepte NL/CR, espace, etc.
void lireCommandesSerie() {
  if (Serial.available() == 0) return;
  String cmd = Serial.readStringUntil('\n'); // lit jusqu'à NL (ou timeout)
  cmd.replace("\r","");   // enlève CR éventuel
  cmd.trim();             // supprime espaces
  int sc = cmd.indexOf(';'); if (sc >= 0) cmd = cmd.substring(0, sc); // s=500;

  if (cmd.length() == 0) return;
  traiterCommande(cmd);
}

void traiterCommande(const String& cmd) {
  if (cmd == "?") { aideConsole(); return; }

  // s=XXX -> fixe le seuil
  if (cmd.startsWith("s=") || cmd.startsWith("S=")) {
    int v = cmd.substring(2).toInt();
    if (v > 0 && v < 1024) {
      SEUIL = v;
      Serial.print(F("Nouveau seuil -> "));
      Serial.println(SEUIL);
    } else {
      Serial.println(F("Seuil invalide (1..1023)."));
    }
    return;
  }

  Serial.println(F("Commande inconnue. Tapez '?' pour l'aide."));
}