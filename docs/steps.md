# Steps from Google Health

The knob asks Google Health for your daily steps every 15 minutes, and when you tap STEPS in HEALTH. It is optional.

**Who can use it:** anyone with a personal Google account. It has been tried with an Android phone and Samsung Health. Google Health also exists for iPhone and [can read Apple Health](https://support.google.com/fitbit/answer/17037331), but nobody has tried that with the knob. There is no other source yet.

**Why it takes so many steps:** Google requires a security review to share one project with more than 100 people, so each owner creates their own. An app for the phone that avoids all this is planned.

## 1. On the phone

1. Install Google Health and sign in with your personal Google account.
2. If another app counts your steps, such as Samsung Health, let it write Steps to Health Connect. Then connect Health Connect in Google Health, under Connections › Partner apps.
3. Check that Google Health shows today's steps.

## 2. In Google Cloud

Use the same account in the [console](https://console.cloud.google.com/).

1. Create a project and enable the [Google Health API](https://console.cloud.google.com/apis/library/health.googleapis.com).
2. In [Branding](https://console.cloud.google.com/auth/branding), fill in the app's name and your email, with External as the audience. Add a home page and a privacy policy address, such as those of your copy of this project.
3. In [Data Access](https://console.cloud.google.com/auth/scopes), add the scope that ends in `activity_and_fitness.readonly`.
4. In [Audience](https://console.cloud.google.com/auth/audience), publish the app. If you leave it in testing, add yourself as a test user and sign in again every 7 days.
5. In [Clients](https://console.cloud.google.com/auth/clients), create one of type Web application with the redirect address `http://localhost:8765/`, and download its JSON file. Keep that file private.

## 3. On the PC

The knob must be on Wi-Fi, connected by USB and outside PC mode.

1. Run `python -m pip install pyserial` once.
2. Open `pc/Google steps.bat` and sign in. Google warns that the app is not verified: it is the one you have just created.
3. Wait for "Done". The PC is not needed any more, and you can delete the JSON file.

If STEPS says SIGN IN, Google no longer accepts the permission: open the same program again.

## If something fails

| What you see | What to do |
|---|---|
| "Access blocked" when signing in | Publish the app in Audience, or add yourself as a test user |
| `localhost` refuses to connect | The program was closed, or 20 minutes went by. Open it again and use the new tab |
| STEPS says SIGN IN after a week | The app was still in testing. Publish it and sign in again |
| The steps are behind | Open Google Health so that it synchronises, then tap STEPS on the knob |

See [Privacy](../README.md#privacy) for what is kept and where.
