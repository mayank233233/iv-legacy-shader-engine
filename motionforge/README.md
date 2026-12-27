# MotionForge AI — Android alpha

Standalone native Android client for Wan 2.2 Animate via the public IA7Cast Hugging Face Gradio Space.

## Build
- Android Studio with JDK 17 and Android SDK 35, or Gradle 8.9.
- Run `gradle -p motionforge :app:assembleDebug`.
- APK: `motionforge/app/build/outputs/apk/debug/app-debug.apk`.

## Use
1. Select a character image and a reference motion video.
2. Choose Move (animate the still) or Mix (replace the person in the source video).
3. Choose Standard or Pro, then Generate.
4. The app uploads both inputs to the community Space, submits Gradio's queue API, reads the event stream, downloads the result and previews the MP4.

## Free-tier reality and provider contract
This is a best-effort community-hosted demo, not guaranteed free infrastructure. Its owner controls availability, capacity and rate limits. No paid API, billing, auto-upgrade or paid fallback exists in this app. The Space source currently calls Alibaba DashScope using credentials held by the Space operator; this does **not** imply anonymous users receive guaranteed generation capacity. A public Space can require authentication, change its API, or stop serving requests. On failure, open the browser demo.

Provider input restrictions documented in the Space UI: image <5 MB; video <200 MB; video 2–30 seconds; supported image formats JPG/PNG/JPEG/WebP/BMP; video MP4/AVI/MOV. Validate these before generation.

## Privacy
Selected files are uploaded to a third-party Hugging Face Space. Its source shows that it forwards media to Alibaba OSS / DashScope. Do not upload private or sensitive media; only upload content you have rights and permission to use. This alpha currently uses cache files and does not retain a project library.

## Known limitations
- Provider endpoint and Gradio schema are based on the Space's published source; live end-to-end generation and Android device tests remain required.
- No project database, timeline editor, templates, or background job persistence yet.
- Queue event-stream parsing is best-effort and may need adjustment if the Space changes its Gradio version.
