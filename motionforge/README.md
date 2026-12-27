# MotionForge AI — Android alpha

MotionForge is a native Android client for character animation using a reference image and a driving video. The current provider adapter targets the public IA7Cast Wan2.2 Animate Gradio Space.

## Build

- JDK 17, Android SDK 35 and Gradle 8.9.
- Run gradle with tasks :app:testDebugUnitTest and :app:assembleDebug in the motionforge project.
- APK: motionforge/app/build/outputs/apk/debug/app-debug.apk.

## Current features

- Native image/video import into app-private project storage.
- Wan2.2 Animate Move (animate the still image) and Mix (replace the person in the reference video) modes.
- Standard and Pro provider quality choices.
- Input validation against the provider's published size, duration, format and dimension limits.
- Gradio upload, queue event-stream, result URL and MP4 download handling.
- Saved project history and a local "My Motion Clips" library.
- Project-associated Instagram post/Reel URL field. It opens the URL in the official app/browser; it does not scrape Instagram or fetch private/login-gated content. A reference video still has to be imported as a file.
- Local output preview, stream-copy trim/export using Android MediaExtractor/MediaMuxer, and MP4 sharing.
- Configurable HTTPS base URL for a compatible Gradio Space.
- Interrupted generation requests are marked as interrupted on next launch; they can be retried manually.

## Free inference and privacy

The default Space is community-hosted and its current app.py uses an operator-held DASHSCOPE_API_KEY, uploads media to Alibaba OSS, and submits an asynchronous DashScope video-synthesis task. This means requests may be free to this app's user while the Space operator pays for inference. It is not a guaranteed free public service: the Space owner controls capacity, quotas, uptime and continued access. No paid account, billing or automatic paid fallback is configured in MotionForge.

Selected media is uploaded to the configured third-party provider. Do not upload sensitive media. Use only files you own or have permission to use. The app displays a consent requirement before submitting.

## Honest capability boundaries

This is not a local on-device video-generation model. Wan2.2-Animate-14B is too large for ordinary Android-phone inference, so the app delegates generation to a remote provider.

The current provider API exposes only the reference image, driving video, Move/Mix mode and Standard/Pro quality. MotionForge does not pretend to offer controls the provider cannot receive. Built-in template-video packs, multi-character composition, background replacement, camera control, face sliders, layer compositing and keyframe animation are not implemented in this alpha. The personal clip library is made from videos imported by the user; it is not a bundled choreography catalogue.

Generation remains dependent on the live Space/API contract and a real service-side inference result. CI can verify compilation and unit tests, but cannot prove service-side video generation or Android hardware compatibility.
