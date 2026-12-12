const http = require('http');
http.createServer((req, res) => res.end('Server is running')).listen(process.env.PORT || 10000);
const admin = require('firebase-admin');
const nodemailer = require('nodemailer');

// 1. Initialize Firebase Admin
// The JSON key is stored in the Render Environment Variable as a string
const serviceAccount = JSON.parse(process.env.FIREBASE_SERVICE_ACCOUNT);
admin.initializeApp({
  credential: admin.credential.cert(serviceAccount),
  databaseURL: "https://smart-medicine-box-8d91a-default-rtdb.asia-southeast1.firebasedatabase.app"
});

const db = admin.database();

// 2. Initialize Email Transporter (Gmail)
const transporter = nodemailer.createTransport({
  service: 'gmail',
  auth: {
    user: process.env.GMAIL_EMAIL,
    pass: process.env.GMAIL_APP_PASSWORD
  }
});

console.log("Server started. Listening for database events...");

// 3. Listen to the settings to get the family's target email address
let familyEmail = "";
db.ref("settings/familyEmail").on("value", (snap) => {
  familyEmail = snap.val();
  console.log("Target Family Email updated to:", familyEmail);
});

// 4. Listen for "MISSED" alerts
db.ref("alerts").limitToLast(1).on("child_added", (snapshot) => {
  const alert = snapshot.val();
  if (!familyEmail) {
    console.log("No family email set. Skipping email notification.");
    return;
  }
  
  const mailOptions = {
    from: process.env.GMAIL_EMAIL,
    to: familyEmail,
    subject: "⚠️ Medicine NOT Taken!",
    text: `Alert: The ${alert.chamber} medicine was NOT taken at ${alert.time}.`
  };

  transporter.sendMail(mailOptions, (error, info) => {
    if (error) console.log("Email Error:", error);
    else console.log("Missed Alert Email sent: " + info.response);
  });
});

// 5. Listen for "TAKEN" logs
db.ref("logs").limitToLast(1).on("child_added", (snapshot) => {
  const log = snapshot.val();
  if (log.event === "TAKEN" && familyEmail) {
    const mailOptions = {
      from: process.env.GMAIL_EMAIL,
      to: familyEmail,
      subject: "✅ Medicine Taken",
      text: `Good news: The ${log.chamber} medicine was taken at ${log.time}.`
    };

    transporter.sendMail(mailOptions, (error, info) => {
      if (error) console.log("Email Error:", error);
      else console.log("Taken Email sent: " + info.response);
    });
  }
});