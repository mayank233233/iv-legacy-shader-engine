# MotionForge Privacy Policy

Last updated: 27 December 2026

## Scope

MotionForge is an Android application for generating and editing AI-assisted character-animation videos. This policy describes the current 1.3.1-alpha client and its default third-party provider. The provider may change, so this policy must be rechecked whenever the provider integration changes.

## Data stored on your device

The app copies selected media into its private application storage. This can include:
- Character images and motion-reference videos selected for a generation.
- Overlay images added in the editor.
- Generated and edited video exports.
- Project names, statuses, local file paths, motion mode, quality choice and editor keyframes.
- Saved motion-clip entries and the configured provider URL.

Project history and editor settings are stored in app preferences. The app does not currently provide cloud project synchronization or a dedicated "delete all imported files" command. Removing a project removes its history entry but does not necessarily remove its copied media. Clearing the app's storage or uninstalling the app removes its private app data under normal Android behaviour.

## Media sent to the generation provider

When you press Generate, the app uploads the selected character image and motion video to the HTTPS Gradio provider configured in Settings. The default provider is a community-operated Hugging Face Space. Its published source uses an operator-managed DashScope credential and forwards uploaded image/video material to Alibaba Cloud services for video synthesis and object storage.

The Space operator and the underlying provider are independent third parties. They may process, retain, log or transfer data under their own policies and terms. MotionForge does not control their systems and cannot guarantee deletion, retention periods, processing location, security, price, quota or availability. A user request may be unavailable when the Space is busy, disabled, changed or out of quota. Do not upload confidential, sensitive, private or identifying media.

Changing the provider URL changes the third party that receives your media. Only use a provider you trust and whose privacy terms you have read.

## Generated media and sharing

Generated and edited videos are kept in app-private storage until you choose to share them through Android's share chooser. The destination app or service then handles the video under its own privacy policy. Studio exports include an AI-generated label.

## Instagram links

The app can save and open a public Instagram post/Reel URL. It does not download, scrape, bypass login controls or access private Instagram content. A video must be separately selected through Android's media picker and uploaded to the configured generation provider.

## Permissions, analytics and advertising

The app requests Internet access to communicate with the configured generation provider. Media is selected through Android's system picker; the app does not request broad access to the entire photo/video library. The current source does not include an advertising SDK, analytics SDK, account registration or in-app payments.

## Reporting and support

The current report button opens the project's GitHub issue page in an external browser. GitHub sign-in may be required. Do not attach private images, videos, credentials or personal information to a report. This external issue link is not a complete in-app reporting/moderation service.

## Children's privacy and appropriate use

The app is not designed or marketed as a service for children. Only animate people who have given permission and whose media you have the right to use. Do not use the app to impersonate, deceive, harass, scam or create abusive material. Keep AI-generated labels visible on exported Studio videos. Third-party providers may have additional restrictions.

## Changes and publisher responsibilities

This is a development-build policy draft. Before public distribution, the publisher must confirm the actual provider's retention and processing practices, arrange an appropriate provider/data-processing agreement, provide a stable public policy URL and ensure Play Console Data safety declarations match the released binary. Questions and project reports can be submitted at:

https://github.com/mayank233233/iv-legacy-shader-engine/issues

