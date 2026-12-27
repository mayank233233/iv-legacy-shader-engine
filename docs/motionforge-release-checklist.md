# MotionForge release checklist

This is a development alpha, not an approved Play Store release. Check every item before submitting a production build.

## App and release engineering

- [ ] Confirm all automated unit tests pass on the exact release commit.
- [ ] Build the release AAB and sign it using the publisher's private upload key.
- [ ] Configure Play App Signing and verify the signed AAB in Play Console.
- [ ] Test a fresh install, upgrade, app-data migration, media imports, sharing and uninstall on physical Android devices.
- [ ] Test on several Android versions and device manufacturers; verify Transformer H.264 encoder compatibility and resource use.
- [ ] Prepare store screenshots, 512 × 512 store icon, feature graphic, support contact and store listing.
- [ ] Ensure target SDK policy is satisfied at submission time.

## AI generation service

- [ ] Replace the community-operated default Space with a first-party controlled backend or obtain a written service arrangement from the provider.
- [ ] Document inference cost, quota, throughput, failure handling, retention and deletion processes.
- [ ] Run real end-to-end Move and Mix generations with test media and verify each supported format.
- [ ] Test timeouts, queue errors, unavailable service, corrupted downloads and retries.
- [ ] Do not ship API secrets in the Android app. Manage provider credentials only on the server.

## User safety, privacy and reporting

- [ ] Add server-side policy moderation and abuse prevention appropriate to generated people/media.
- [ ] Implement a report/flag flow that works inside the app and reaches a monitored developer endpoint. The current GitHub link opens an external browser and is not a complete in-app reporting system.
- [ ] Define a response/appeals process for abusive output reports.
- [ ] Confirm consent/rights requirements and prohibit deceptive impersonation, harassment, scams and abusive use.
- [ ] Review the default provider's processing, retention, subprocessors and international transfers.
- [ ] Host a stable public privacy policy and confirm it matches the final backend and app binary.
- [ ] Complete Play Console Data safety, AI-generated content, ads, target audience and content-rating declarations.

## Commercial and legal readiness

- [ ] Check the app, model, media-processing dependencies, branding and included assets for distribution rights.
- [ ] Confirm terms of service, privacy disclosures, support contact and applicable legal requirements.
- [ ] Do not promise free or unlimited inference unless the operator contractually guarantees it.
- [ ] Publish only after the publisher has reviewed the release and signed artifact.
