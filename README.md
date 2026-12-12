# 💊 Smart Medicine Box for Elderly

A medicine box with 3 chambers: **Morning, Afternoon, Night**.

- ⏰ At medicine time the LED and buzzer turn on. The family gets an email: **"Time to take medicine"**.
- ✅ If the cover is opened within **1 minute**, the family gets an email: **"Medicine was TAKEN"**.
- ❌ If it is **not** opened within **1 minute**, the family gets an email: **"Medicine NOT taken!"** and the website shows a red alert.
- 🔐 The website needs a **family login**.
- 📋 The website shows the box log, medicine times, and each patient's past history (with file uploads).

```
ESP32 box ──WiFi──▶ Firebase (database + login) ◀── Website on Render (family login)
                          │
                          ▼
                 Email server on Render ──▶ Gmail ──▶ family inbox
```

## Folder layout

```
smart-medicine-box/
├── README.md                              ← this guide
├── .gitignore                             ← keeps private files off GitHub
├── website/                               ← the dashboard (Render static site)
│   ├── index.html
│   └── config.js                          ← Firebase settings (safe to publish)
├── server/                                ← the email server (Render web service)
│   ├── index.js
│   └── package.json
├── firebase/
│   └── database.rules.json                ← only logged-in users can read/write
└── esp32/
    └── smart_medicine_box/
        ├── smart_medicine_box.ino         ← the box code
        └── secrets.h                      ← YOUR private settings (fill in on your computer)
```

---

## PART 1: Firebase (you already made the project)

Your project: `smart-medicine-box-8d91a`. Go to **https://console.firebase.google.com** and open it.

### 1.1 Turn on login (email and password)
1. Left menu: **Build → Authentication** → **Get started**.
2. Click **Email/Password** → turn on the first switch → **Save**.

### 1.2 Create the FAMILY login (for the website)
1. In **Authentication**, click the **Users** tab → **Add user**.
2. Type the family email and a strong password. Click **Add user**.
3. Give this email and password to your family. You can add more family users the same way.

### 1.3 Create the BOX login (for the ESP32)
1. Click **Add user** again.
2. Use a second email that you control, for example `yourname+box@gmail.com` (Gmail accepts the `+box` part).
3. Choose a strong password. You will type it into `secrets.h` in Part 6.
   Write both down somewhere safe.

### 1.4 Publish the database rules
1. Left menu: **Build → Realtime Database** → tab **Rules**.
2. Delete everything. Paste the text from `firebase/database.rules.json`. Click **Publish**.

   Now only logged-in users can read or write. The box and the website must log in.

### 1.5 Get the email server key (secret!)
1. Click the **gear icon** (top left) → **Project settings** → tab **Service accounts**.
2. Click **Generate new private key** → **Generate key**. A JSON file downloads.
3. Open it in Notepad. Keep it **secret**. You will paste it into Render in Part 4.
   **Never upload this file to GitHub.**

---

## PART 2: Gmail app password (the email sender)

The server sends emails from a Gmail account. Use a Gmail account only for the box.

1. Go to your Google Account → **Security** → turn on **2-Step Verification**.
2. Go to https://myaccount.google.com/apppasswords (or search "App passwords" in your Google Account).
3. App name: `medicine box` → click **Create**.
4. Copy the 16-letter password (remove the spaces). This is your **GMAIL_APP_PASSWORD**.

---

## PART 3: Upload the project to GitHub

1. Go to **https://github.com** → sign in → click **+** → **New repository**.
2. Name: `smart-medicine-box`. Choose **Public** (or Private). Click **Create repository**.
3. Click **uploading an existing file**.
4. Drag the **contents** of your unzipped `smart-medicine-box` folder into the page (the `website`, `server`, `firebase`, `esp32` folders, `README.md` and `.gitignore`).
5. **Check before you upload:** `esp32/smart_medicine_box/secrets.h` must still say `PASTE_YOUR_...` for WiFi and box login. Your real WiFi and box password must **not** be on GitHub.
6. Click **Commit changes**.

---

## PART 4: Render (free hosting)

Create an account at **https://render.com** and choose **Sign in with GitHub**.

### 4.1 Website (Static Site)
1. Click **New +** → **Static Site**.
2. Choose your `smart-medicine-box` repository → **Connect**.
3. Fill in:
   - **Name:** `smart-medicine-box-site`
   - **Root Directory:** leave **empty**
   - **Build Command:** leave **empty**
   - **Publish Directory:** `website`
4. Click **Create Static Site**. Wait until it says **Live**.
5. Your website link is shown at the top, like `https://smart-medicine-box-site.onrender.com`.

### 4.2 Email server (Web Service)
1. Click **New +** → **Web Service** → choose the same repository → **Connect**.
2. Fill in:
   - **Name:** `smart-medicine-box-email`
   - **Root Directory:** `server`
   - **Runtime:** `Node`
   - **Build Command:** `npm install`
   - **Start Command:** `npm start`
   - **Instance Type:** `Free`
3. Scroll to **Environment Variables** and add these 4 variables:

| Key | Value |
|---|---|
| `GMAIL_USER` | your Gmail address (from Part 2) |
| `GMAIL_APP_PASSWORD` | the 16-letter app password (from Part 2) |
| `FIREBASE_DATABASE_URL` | `https://smart-medicine-box-8d91a-default-rtdb.asia-southeast1.firebasedatabase.app` |
| `FIREBASE_SERVICE_ACCOUNT` | the **whole text** of the JSON file from Part 1.5 (open it in Notepad, select all, copy, paste) |

4. Click **Create Web Service**. Wait until it says **Live**.
5. Click **Logs**. You should see: `Listening for medicine events...`

---

## PART 5: Keep the email server awake (free)

Render's free service sleeps after 15 minutes without visits. A sleeping server cannot send emails. A free website called **UptimeRobot** visits it every 5 minutes for you.

1. Go to **https://uptimerobot.com** → create a free account.
2. Click **+ New monitor**.
   - Monitor type: **HTTP(s)**
   - Friendly name: `medicine box email`
   - URL: `https://smart-medicine-box-email.onrender.com` (use YOUR link from Render)
   - Monitoring interval: **5 minutes**
3. Click **Create monitor**.

---

## PART 6: Set up the box (Arduino IDE)

### 6.1 Install the software
1. Download **Arduino IDE 2** from https://www.arduino.cc/en/software and install it.
2. Go to **File → Preferences**. In **Additional boards manager URLs**, paste:
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json` → **OK**.
3. Go to **Tools → Board → Boards Manager**. Search `esp32`. Install **esp32 by Espressif Systems**.
4. Go to **Tools → Board** → choose **ESP32 Dev Module**.
5. Go to **Tools → Port** → choose the port your ESP32 uses (for example `COM3`).
6. Install two libraries (click the **Library** icon on the left):
   - Search `RTClib` → install the one by **Adafruit**.
   - Search `ArduinoJson` → install the one by **Benoit Blanchon** (version **7**).

### 6.2 Fill in your private settings
1. Open `esp32/smart_medicine_box/secrets.h` on your computer.
2. Replace these with your own values (keep the quotes):
   - `WIFI_SSID` → your WiFi name
   - `WIFI_PASSWORD` → your WiFi password (check capital **I** and lowercase **l**)
   - `BOX_EMAIL` → the box login email from Part 1.3
   - `BOX_PASSWORD` → the box login password from Part 1.3
3. The Firebase API key is already filled in.
4. Save the file.

> WiFi must be **2.4 GHz**. The ESP32 cannot use 5 GHz WiFi.

### 6.3 Upload (two uploads)
1. Open `smart_medicine_box.ino` in Arduino IDE. Keep `secrets.h` in the same folder.
2. Set `SET_RTC_TIME_ONCE` to `true`. Click **Upload** (→).
3. Set it back to `false`. Click **Upload** again.
4. Open **Tools → Serial Monitor** and set **115200** (bottom right).
5. You should see:
   - `WiFi connected!`
   - `Box logged in to Firebase.`
   - `Smart medicine box is ready!`

---

## PART 7: Wiring (from your pin table)

| Part | Connect to |
|---|---|
| DS3231 VCC | 3.3V |
| DS3231 GND | GND |
| DS3231 SDA | D21 |
| DS3231 SCL | D22 |
| Reed switch Morning | D18 and GND |
| Reed switch Afternoon | D19 and GND |
| Reed switch Night | D32 and GND |
| LED Morning | D25 → 220Ω resistor → LED long leg; short leg → GND |
| LED Afternoon | D26 → 220Ω → LED → GND |
| LED Night | D27 → 220Ω → LED → GND |
| Buzzer (+) | D23 |
| Buzzer (–) | GND |

Put a small magnet on each cover. When the cover is **closed**, the magnet must be right next to its reed switch.

---

## PART 8: Use the website

1. Open your Render website link (Part 4.1).
2. Log in with the **family** email and password (Part 1.2).
3. Click **🔔 Turn on notifications**.
4. Type the **family email** (the one that should get the emails). Click **Save times and email**.
5. Click **Send test email**. Wait 1 minute and check the inbox (and spam).
6. Set the **Morning, Afternoon, Night** times. Click **Save times and email**.

---

## PART 9: Test everything

1. Set **Morning** to **2 minutes from now**. Click **Save times and email**. Wait 30 seconds.
2. At that time:
   - The **Morning LED** turns on and the **buzzer** beeps.
   - The family gets **"Time to take Morning medicine"**.
3. **Test A (taken):** open the Morning cover. The LED and buzzer stop. The family gets **"Morning medicine was TAKEN"**.
4. **Test B (missed):** do not open it. After exactly **1 minute** the family gets **"Morning medicine was NOT taken!"**. The website shows a red alert.
5. Click **Mark as seen** on the website to clear the alert.

---

## Problems and fixes

| Problem | What to do |
|---|---|
| Website says "Login failed" | Check the email and password. Check that the user exists in Firebase → Authentication → Users. |
| Website says "Permission denied" | Check that the rules were published (Part 1.4). |
| Serial Monitor: `Box login FAILED (code 400)` | Check `BOX_EMAIL` and `BOX_PASSWORD` in `secrets.h`. Check that Email/Password is turned on. |
| Serial Monitor: `Clock (DS3231) not found` | Check the SDA (D21) and SCL (D22) wires. They must not be swapped. |
| Serial Monitor: `WiFi not connected` | Check the WiFi name and password. WiFi must be 2.4 GHz. |
| Box says OFFLINE | Check `FIREBASE_URL`. Remove any `/` at the end. |
| No email arrives | Check the family email on the website. Check spam. Check the Render **Logs** for `Email sent` or errors. |
| Render logs say `MISSING SETTINGS` | Add all 4 environment variables in Render (Part 4.2, step 3). |
| Emails stop after a while | Check UptimeRobot (Part 5). The free Render server must be visited every 5 minutes. |
| Two OPENED lines for one open | Add a 0.1 µF capacitor across each reed switch. |
| Upload fails | Unplug and plug the ESP32. Hold the **BOOT** button when "Connecting..." appears. |

---

## Safety notes

- **Never** upload `secrets.h` (with real passwords) or the Firebase service account JSON to GitHub.
- If a password or key was shared by mistake, change it right away: WiFi router, Firebase user password, Gmail app password (delete it and make a new one), and create a new service account key.
- The website is protected by the family login. Only share the login with trusted family members.
- This is a home project, not a medical device. Keep a human in the loop for important medicines.
