# MotionForge AI — Android alpha

MotionForge is a native Android client for character animation using a reference image and a driving video. The current provider adapter targets the public IA7Cast Wan2.2 Animate Gradio Space.

## Build

- JDK 17, Android SDK 36 and Gradle 8.13.
- CI runs `:app:testDebugUnitTest`, `:app:assembleDebug` and `:app:bundleRelease`.
- Debug APK: `motionforge/app/build/outputs/apk/debug/app-debug.apk`.
- Release AAB: `motionforge/app/build/outputs/bundle/release/app-release.aab` (unsigned validation output until a publisher upload key is configured).

## Current features

- Native image/video import into app-private project storage.
- Wan2.2 Animate Move (animate the still image) and Mix (replace the person in the reference video) modes.
- Standard and Pro provider quality choices.
- Input validation for supported file types, readable metadata, provider duration limits and upload-size limits. High-resolution and unusually small/wide/tall source media are locally normalized before upload: images are fitted into a provider-compatible canvas, and videos are transcoded with Media3 while preserving the full frame using fit/letterbox behavior. Original imports are not overwritten. The model still receives a normalized resolution, not unlimited source pixels; resizing very large inputs necessarily reduces pixel detail.
- Gradio upload, queue event-stream, result URL and MP4 download handling. HTTP/HTML proxy failures are converted into short readable messages instead of displaying raw HTML.
- Saved project history and a local "My Motion Clips" library.
- Project-associated Instagram post/Reel URL field. It opens the URL in the official app/browser; it does not scrape Instagram or fetch private/login-gated content. A reference video still has to be imported as a file.
- Media3 Studio with source-video preview, trimming, image/text overlay tracks, interpolated keyframes, camera pan/zoom/rotation, H.264 MP4 export and visible AI-generated label.
- Configurable HTTPS base URL for a compatible Gradio Space; downloaded results require HTTPS, and MP4 output size is capped while streaming.
- Interrupted generation requests are marked as interrupted on next launch; they can be retried manually.

## Free inference and privacy

The default Space is community-hosted and its current app.py uses an operator-held DASHSCOPE_API_KEY, uploads media to Alibaba OSS, and submits an asynchronous DashScope video-synthesis task. This means requests may be free to this app's user while the Space operator pays for inference. It is not a guaranteed free public service: the Space owner controls capacity, quotas, uptime and continued access. No paid account, billing or automatic paid fallback is configured in MotionForge.

Selected media is uploaded to the configured third-party provider. Do not upload sensitive media. Use only files you own or have permission to use. The app displays a consent requirement before submitting.

## Honest capability boundaries

This is not a local on-device video-generation model. Wan2.2-Animate-14B is too large for ordinary Android-phone inference, so the app delegates generation to a remote provider. The editor's timeline and overlays are post-processing controls; they do not add features to the remote generation model.

The current provider API exposes only the reference image, driving video, Move/Mix mode and Standard/Pro quality. MotionForge does not pretend to offer controls the provider cannot receive. Built-in template-video packs, automatic Instagram video importing, multi-character AI composition, background replacement, face sliders and a live composite preview are not implemented. Overlay/camera keyframes are available in the post-processing Studio. The personal clip library is made from videos imported by the user; it is not a bundled choreography catalogue.

Generation remains dependent on the live Space/API contract and a real service-side inference result. CI can verify compilation and unit tests, but cannot prove service-side video generation or Android hardware compatibility.


## Release engineering status (1.3.1-alpha)

The app now has a Media3 editing studio with trim controls, image/text overlay tracks, interpolation between keyframes, camera pan/zoom/rotation and H.264 MP4 export. Studio exports include a visible AI-generated label. Input copies are size-bounded before being saved to app-private storage. The provider adapter uses MIME types matching the imported file, accepts HTTPS result URLs only and validates the returned MP4 container.

### What this project does not provide

- AI inference is remote. The default Gradio Space is operated by a third party and forwards media to an operator-configured service. The operator controls credentials, quotas, data retention, cost and availability. MotionForge does not guarantee free or unlimited generation.
- Instagram URLs are opened in the browser/app only. There is no Instagram scraping, login bypass or automatic video import.
- Studio overlays are applied on export; the preview currently shows the source video rather than a live composite preview.
- The public report action opens GitHub in an external browser. It is not a native in-app moderation/report submission endpoint.
- There is no first-party inference backend, content-moderation service, login/account system, cloud project sync or resumable server queue.

### CI and release

CI runs unit tests, assembles a debug APK and builds a release Android App Bundle (AAB). The AAB generated without the publisher's upload key is an **unsigned validation artifact**, not a Play-ready upload. The publisher must sign with a private upload key and configure Play App Signing.

Before a public release, the publisher must complete real-provider end-to-end testing; test on multiple physical Android devices; obtain a stable provider agreement or operate a controlled inference backend; implement in-app harmful-content reporting and moderation; publish and verify a privacy policy; complete Play Console Data safety/content-rating declarations; supply store graphics and support contact details; and test signed release installation and upgrade paths.

Do not describe this alpha as a complete Viggle replacement or promise that its generation service is free, unlimited or always available.
