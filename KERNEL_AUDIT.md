# Mint Kernel Audit and Repair Log

## Scope

- Repository: `crypto143007-ship-it/android_kernel_samsung_exynos9610_mint`
- Audit branch: `audit/mint-kernel-audit`
- Protected baseline: `ultimate-a50` (left unchanged)
- Device: Samsung Galaxy A50 (a50), Exynos 9610
- Source baseline observed: Linux 4.14.357-openela
- Upstream lineage: FreshROMs / Mint kernel
- Audit started: 2026-12-11

All repairs in this log are isolated to the audit branch. No pull request is being created.

## Confirmed findings and repairs

### FIXED — SELinux boot argument was always permissive (critical)

**File:** `build.sh`, `BUILD_IMAGE()`

The boot image command line unconditionally contained
`androidboot.selinux=permissive`, including builds that did not request the
permissive option. This defeated the intended enforcing/permissive build split.

**Repair:** Build the command line with `loop.max_part=7` by default and append
`androidboot.selinux=permissive` only when `--permissive` is selected.
The default build no longer injects a permissive SELinux boot argument.

### FIXED — AOSP fstab edit happened after ramdisk creation (high)

**File:** `build.sh`, `BUILD_RAMDISK()` / `BUILD_PACKAGE()`

The AOSP-specific `sed` operation ran in `BUILD_PACKAGE()`, after
`BUILD_RAMDISK()` had already created the cpio archive. It therefore did not
change the fstab stored in the boot ramdisk. The operation was also duplicated
and modified the tracked source ramdisk in-place.

**Repair:** Copy the source ramdisk into the build temporary directory, apply
the AOSP product-line removal to the staged fstab before creating the cpio
archive, and leave the tracked source ramdisk unchanged. Removed the late,
duplicated edit.

### FIXED — Pipeline failures could be hidden (high)

**File:** `build.sh`

Build and packaging commands pipe output through `sed`. Without pipeline
failure handling, the pipeline could report the status of `sed` rather than
the failed build command.

**Repair:** Enable Bash `errexit` and `pipefail` in the build script so failed
commands and failed pipeline elements stop the build instead of proceeding to
packaging.

### FIXED — toolchain setup failed on a tracked broken symlink (high)

**Files:** `toolchain` (repository root), `build.sh`, `VERIFY_TOOLCHAIN()`

The repository tracked a symlink named `toolchain` pointing to the
machine-specific absolute path `/home/gord/toolchains/proton`. On GitHub
Actions that target does not exist, so the build script treated the path as
missing and then failed to clone because the broken symlink still occupied the
destination.

**Repair:** Removed the machine-specific symlink from this audit branch. The
build script now removes a broken toolchain symlink safely, verifies that an
existing toolchain directory is a Git worktree before pulling, uses a
fast-forward-only update, and reports unusable path collisions clearly.

### FIXED — unsupported Android targets were silently clamped or failed late (medium)

**File:** `build.sh`, Android platform argument validation

The script clamped values above Android 13 to Android 12, but this tree only
contains the matching Mint Android 11 and 12 configuration fragments. Android
13 could pass the range check and then fail later because its config fragments
were absent; larger values were silently changed to 12.

**Repair:** Accept only Android 11 and 12 and reject every other value with a
clear error before toolchain setup or build work begins.

### FIXED — development workflow's explicit enforcing flag was ignored (low)

**File:** `build.sh`, option parser

The development matrix passes `-e` for enforcing builds, but the parser only
recognized `-p`. Enforcing happened to remain the default, but `-e` was silently
treated as an unused positional argument.

**Repair:** Added explicit `-e` / `--enforcing` handling and documented it in
build help. It explicitly selects the non-permissive build mode.

## Validation status

- [x] Repository write access verified.
- [x] Isolated audit branch created from `ultimate-a50`.
- [x] Static patch-context assertions passed for all three repairs.
- [x] Bash syntax and ShellCheck error-level validation in GitHub Actions.
- [ ] Enforcing OneUI kernel build and boot-image packaging.
- [ ] Permissive build verification.
- [ ] AOSP ramdisk archive inspection.
- [ ] Device boot and hardware validation on a physical Galaxy A50.

The first build attempt passed all static checks but stopped at the broken
tracked toolchain symlink. That path has now been removed and the setup logic
repaired; a subsequent build run is required to establish compilation.

A successful source edit is not evidence of a successful kernel build or a
bootable image. Do not mark those pending checks complete until their workflow
logs or device test results are available.

## Next audit areas

1. Build-system and toolchain reproducibility, dependency checks, and artifact integrity.
2. Exynos9610 device tree, DTB/DTBO packaging, boot header and offsets.
3. Samsung clock, power-domain, regulator, PMIC, thermal, battery and charging paths.
4. Display, camera, audio, USB/MTP, Wi-Fi/Bluetooth and modem integration.
5. Memory management, zRAM, LMK/PSI, scheduler, CPU/GPU frequency and thermal safety.
6. KernelSU submodule and configuration compatibility.
7. Static analysis, compiler warnings, config validation and regression testing.

## Change policy

- Do not modify `ultimate-a50` or any `main` branch.
- Do not open a pull request.
- Do not force-push, rewrite history, or delete existing branches.
- Preserve the existing Mint source and device support.
- Keep this report updated as findings are confirmed, repaired, and tested.


## Follow-up audit — Android 17 target and SELinux intent (2026-12-11)

### CORRECTION — SELinux permissive is intentional for this target

The Galaxy A50 Mint development ROM target is Android 17 / One UI 9. The permissive SELinux boot configuration is intentional and must be preserved; do not classify permissive mode itself as a kernel defect or silently change the default target to enforcing.

The initial build-script repair only controls the mkbootimg --cmdline argument. The board DTBO source arch/arm64/boot/dts/exynos/exynos9610-universal9610.dts independently contains androidboot.selinux=permissive in its chosen.bootargs. Therefore, the earlier CI job named enforcing OneUI build does not prove that the resulting device boots enforcing: the DTBO bootargs must also be accounted for. Treat SELinux mode as intentionally permissive for this development target, and remove or redesign any enforcing-mode claims/tests unless the user explicitly asks for enforcing mode.

### BLOCKER — Android 17 / One UI 9 is not represented by the current build matrix

The current build.sh explicitly accepts only Android 11 and 12, and the matching Mint config fragments are mint_partial-deknox-11.config and mint_partial-deknox-12.config. The device database also reports PLATFORM_VERSION=12.0.0 and patch level 2022-09. The latest successful CI build is explicitly an Android 12 OneUI build, not an Android 17 build.

This is a build-target/metadata gap, not proof that Linux 4.14 cannot boot the Android 17 ROM. Do not simply change the accepted number to 17 or relabel the artifact: first compare the Android 17 ROM's vendor interfaces, kernel requirements, boot image format, DTB/DTBO expectations, modules and required kernel configuration against this 4.14.357 source. Until that compatibility audit and a matching build are complete, Android 17 boot compatibility is UNVERIFIED.

### Hardware/device-tree audit — initial observations

- The A50 device build uses the Exynos9610 SoC tree and the exynos9610-universal9610.dtbo board overlay.
- The overlay identifies the board as UNIVERSAL9610 A50 Rev 0.1, and contains board-specific PMIC/regulator, display, camera and modem data.
- The overlay's chosen bootargs include permissive SELinux independently of the build-script command line.
- The source contains Exynos9610 clock, power-domain, reserved-memory, camera, display and battery DTSI files; presence alone does not prove each path is correctly configured or functional on the target ROM.

No hardware-driver defect is marked confirmed from source inspection alone. Continue with DTB/DTBO packaging and board-revision validation, then audit PMIC/charging, thermal, display, camera, USB, SCSC Wi-Fi/Bluetooth and modem integration against the target Android 17 vendor image.

### Updated verification record

- [x] GitHub Actions run 11 completed successfully.
- [x] Static checks and AOSP ramdisk staging test passed.
- [x] OneUI Android 12 kernel compilation completed.
- [x] Boot image and ZIP packaging completed and artifact uploaded.
- [ ] Permissive Android 17 / One UI 9 build.
- [ ] Validate the DTB and DTBO actually packaged and selected by the A50 boot chain.
- [ ] Physical Galaxy A50 boot and hardware regression testing.

The successful CI artifact is named MintBeta-11.A12.OneUI4-Enforcing_A50.CI.zip; it is an Android 12 build. It must not be represented as an Android 17 image or a device-verified build.


### HIGH — DTBO image is built but discarded before installation

The successful CI log confirms that all six A50 Samsung overlays are compiled and arch/arm64/boot/dtbo_exynos.img is generated. However, build.sh BUILD_PACKAGE() only moves arch/arm64/boot/dtb_exynos.img into the ZIP as dtb.img. The AnyKernel installer then flashes only the DTB using flash_generic dtb; it never packages or flashes dtbo_exynos.img. As a result, changes made to the A50 board DTBO sources are not delivered by the generated ZIP, while the device continues using whatever DTBO image was already on the phone.

This is a confirmed build/installer artifact-flow omission. Before repairing it, verify the A50 partition map, expected DTBO image format, board-revision selection and AnyKernel flash helper semantics. Do not blindly write a guessed partition name or replace the device's DTBO partition. Add a guarded DTBO package/flash path only after those checks and a dedicated artifact inspection test.

### HIGH — One UI installer integration is hard-coded to vendor SDK 30

File: tools/make/package/anykernel.sh. The One UI path applies Mint's vendor build.prop changes, init.mint.rc, fstab.sqzr, and Pageboost/RAM Plus init integration only when ro.vendor.build.version.sdk equals 30. Every other One UI vendor SDK falls into a message saying One UI 4 already has RAM Plus and skips those changes. This is not an Android 17 / One UI 9 integration path. The installer must be audited against the actual target vendor SDK, filesystem type (EROFS versus ext4), init rc locations, swap/pageboost services and current One UI RAM Plus behavior before applying modifications. Do not force legacy vendor edits onto a modern read-only vendor partition.



### REPAIR — restore permissive as the default A50 development build mode

The build script now initializes BUILD_KERNEL_PERMISSIVE=true, so a normal A50 development build retains the project's intended permissive behavior. The explicit -e/--enforcing option remains available as an opt-in override; -p/--permissive continues to select permissive mode explicitly. The audit workflow was changed from an enforcing-labeled Android 12 build to a permissive-labeled Android 12 build and invokes -p. This validates the legacy build path only; Android 17 / One UI 9 support remains unverified and is not implied by this Android 12 CI job.

- [x] Default permissive mode restored in build.sh.
- [x] CI workflow now requests the permissive configuration and labels its artifact accordingly.
- [ ] Validate updated build script and permissive configuration in GitHub Actions (latest run #15 pending at documentation update).


## Continued audit — DTB/DTBO artifact-flow verification (2026-12-11)

### CI result — Run #15

GitHub Actions run `48819881342` completed successfully. The job's static checks, build-script syntax checks, repair guards, AOSP ramdisk staging test, permissive One UI Android 12 kernel build, and artifact upload all completed successfully.

**Scope limitation:** this is still the legacy Android 12 build target. It does not validate Android 17 / One UI 9 compatibility or physical-device bootability.

### CONFIRMED — DTBO output is omitted from the installable ZIP

Source inspection confirms all of the following:

- `arch/arm64/boot/Makefile` defines `dtbo_exynos.img` as a build target assembled from Samsung overlay objects.
- `arch/arm64/boot/dts/Makefile` lists six A50 overlays: revisions `00`, `01`, `02`, `03`, `04`, and `06`.
- `build.sh` moves `dtb_exynos.img` to the package staging directory as `dtb.img`, but does not move `dtbo_exynos.img`.
- `tools/make/package/anykernel.sh` calls `flash_generic dtb` after flashing boot and contains no DTBO installation step.

This confirms the DTBO artifact-flow omission. It does **not** yet establish which overlay revision is correct for every A50 board, the actual DTBO partition name/layout on the target device, or whether the AnyKernel helper supports the required image format and write method.

### SAFETY HOLD — no DTBO flashing change yet

Do not add a guessed `dtbo` partition write or select a board overlay based only on the source filename. Before changing the installer, obtain and verify:

1. The exact partition map/PIT for the target SM-A505F variant and its DTBO partition identifier.
2. The stock device's DTBO image/header and overlay table, including board ID/revision matching.
3. The boot chain's expected DTBO image format and whether the bootloader or vendor boot flow consumes a separate DTBO partition on this device.
4. The exact AnyKernel `flash_generic` implementation and its handling of partition lookup, image validation, and write failures.
5. A package-level test proving the selected DTBO is included and that the installer refuses to write if the partition cannot be positively identified.

Until those checks are complete, the correct action is to preserve the current installer and document the omission, not to risk overwriting an unknown partition.

### Related installer compatibility observation

The A50 device database still declares Android platform metadata as `12.0.0` with patch level `2022-09`. The AnyKernel One UI integration also applies its legacy Pageboost/RAM Plus modifications only when vendor SDK is exactly `30`; other One UI SDK values skip those edits. This remains a compatibility gap for the Android 17 / One UI 9 target, not a reason to force legacy vendor modifications onto a modern vendor image.

### Updated validation record

- [x] Run #15 permissive Android 12 One UI build and package completed successfully.
- [x] Confirmed six A50 DTBO overlay inputs are declared in the DTS Makefile.
- [x] Confirmed DTBO image target exists in the ARM64 boot Makefile.
- [x] Confirmed build packaging stages DTB but omits DTBO.
- [x] Confirmed AnyKernel installer flashes DTB only.
- [ ] Verify A50 PIT/partition map and stock DTBO format.
- [ ] Verify AnyKernel flash helper implementation.
- [ ] Validate board-revision selection against physical-device identity.
- [ ] Add guarded DTBO packaging/install only after the above checks.
- [ ] Android 17 / One UI 9 compatibility and physical-device testing remain pending.

### SELinux target clarification

The authoritative target for this development branch remains **permissive by default**. SELinux permissive mode is intentional and is not classified as a defect. The explicit enforcing override is retained only as an opt-in build option. The successful Run #15 artifact validates the permissive legacy Android 12 build path; it does not establish Android 17 compatibility.


## Continued audit — SM5713 charging and fuel-gauge review (2026-12-11)

### Scope inspected

Reviewed the A50 board overlay's SM5713 I2C declaration, battery/fuel-gauge device-tree data, and the source files:

- `drivers/battery_v2/sm5713_charger.c`
- `drivers/battery_v2/sm5713_fuelgauge.c`
- `drivers/battery_v2/Makefile`
- `drivers/battery_v2/Kconfig`

The device tree declares SM5713 on I2C bus 1 at address 0x49, enables the charger/fuel-gauge data nodes, and names the Samsung battery charger and fuel-gauge supplies. This establishes the intended hardware binding, not physical operation.

### HIGH — SM5713 charger probe/remove cleanup is incomplete (source-confirmed)

**File:** `drivers/battery_v2/sm5713_charger.c`

The probe path allocates charger state, creates a workqueue, initializes delayed work and a wake lock, registers two power supplies, creates a sysfs attribute, and requests multiple IRQs. The failure labels do not unwind all resources acquired earlier in that sequence.

Confirmed gaps from source inspection:

- If `create_singlethread_workqueue()` fails, probe returns immediately without freeing the allocated charger state or destroying its mutex.
- If a later power-supply or IRQ setup step fails, the error path does not consistently destroy the workqueue, cancel delayed work, destroy the wake lock, or free IRQs already requested.
- The remove callback unregisters only the charger power supply and frees the charger structure. It does not unregister the OTG supply, release requested IRQs, cancel/destroy work, destroy the wake lock, or destroy the workqueue.

This is a lifecycle/resource-management defect. A repair needs explicit acquisition tracking and reverse-order unwind labels; blindly adding unconditional cleanup risks freeing resources that were never acquired. The exact power-supply registration error-pointer handling should also be checked against this tree's power-supply core before patching.

**Status:** documented; repair pending a complete probe/remove cleanup patch and compile validation.

### MEDIUM — SM5713 fuel-gauge IOCV history length is not validated before indexing/division (source-confirmed guard omission)

**File:** `drivers/battery_v2/sm5713_fuelgauge.c`, `sm5713_fg_calculate_iocv()`

The function extracts `roop_max` from the low nibble of the fuel-gauge history status register and clamps only values above `FG_INIT_B_LEN`. It does not reject or handle values below three before:

- dividing accumulated values by `roop_max - 2`;
- indexing `roop_max - 1`, `roop_max - 2`, and `roop_max - 3`.

A malformed, reset, or otherwise unexpected history count can therefore cause division by zero/negative division and invalid array indexing. Normal SM5713 operation may constrain this field, so hardware-level reachability still needs confirmation; the function should nevertheless validate the count before using it.

**Status:** source-level robustness defect documented; no hardware behavior assumed and no code change made yet.

### Additional review notes

- The charger and fuel-gauge drivers are included through the Samsung battery-v2 Kconfig/Makefile selections.
- The charger parser uses a global node-name lookup for `battery` and silently falls back to 4200 mV and 4500 mA if properties are absent. The target DT currently supplies board battery data, but the parser's node lookup and defaults need a separate binding/variant review.
- Charger register read helpers in the inspected property paths do not consistently propagate I2C read errors before interpreting the output byte. Audit all call sites and the low-level helper contract before treating this as a separate confirmed defect.
- Do not change charge voltage/current limits or fuel-gauge calibration tables without matching Samsung A50 battery specifications and physical measurements.

### Updated status

- [x] SM5713 device-tree binding and A50 battery-data node located.
- [x] Charger probe/remove resource-lifecycle gaps identified.
- [x] Fuel-gauge IOCV history-count validation gap identified.
- [ ] Verify low-level SM5713 I2C helper return contracts and all caller error handling.
- [ ] Implement staged charger probe/remove cleanup.
- [ ] Add bounds validation and safe fallback for invalid IOCV history counts.
- [ ] Run static checks and GitHub Actions build after repairs.
- [ ] Physical charge/OTG/fuel-gauge/thermal regression testing remains mandatory.

## Continued audit — SM5713 I2C error-path review (2026-12-11)

### CONFIRMED — SM5713 low-level I2C helpers return errors that callers must check

**Files:** `drivers/mfd/sm5713_core.c`, `drivers/battery_v2/sm5713_charger.c`, `drivers/battery_v2/sm5713_fuelgauge.c`

The low-level helper contracts are now verified from the MFD core:

- `sm5713_read_reg()` returns 0 on success and a negative I2C errno after its retries fail; it writes the destination byte only on success.
- `sm5713_read_word()` returns the 16-bit register value on success and a negative I2C errno after its retries fail.
- `sm5713_bulk_read()` returns 0 on success and a negative errno on failure.

The callers must therefore test the return value before using the destination byte or interpreting a word as register data.

### HIGH — IOCV calculation consumes failed I2C reads as register values

**File:** `drivers/battery_v2/sm5713_fuelgauge.c`, `sm5713_fg_calculate_iocv()`

The initial read of `SM5713_FG_REG_END_V_IDX` is assigned to `ret`, but its negative-error case is not handled before bit tests and extraction of `roop_max`. Subsequent voltage/current history reads are also used in arithmetic, comparisons and buffer storage without checking for negative errors.

This compounds the history-count defect: a failed status read can be mistaken for a count, and failed history reads can contaminate the IOCV calculation. The function must fail safely or use a documented, validated fallback before any buffer indexing or arithmetic. The appropriate caller behavior and fallback semantics must be checked before implementation; do not silently substitute a battery voltage or calibration value.

### MEDIUM — charger property paths ignore read failures

**File:** `drivers/battery_v2/sm5713_charger.c`

Examples confirmed in source include:

- `psy_chg_get_online()` ignores the return from `sm5713_read_reg()` before decoding the status byte.
- `psy_chg_get_status()` performs three register reads and decodes their destination bytes without checking any return value.
- `psy_chg_get_health()`, `psy_chg_get_charge_type()`, and `psy_chg_get_present()` similarly decode data after unchecked reads.
- Several current/voltage getter helpers also ignore the read result before deriving a reported value.

Because `sm5713_read_reg()` leaves the destination untouched on failure, these paths can report stale or uninitialized stack data as charger state. Each path should propagate the negative errno through the power-supply property callback, or use an explicitly justified safe fallback where the callback contract requires one.

### Repair sequencing and safety

No charging limits, register programming, battery calibration or DT hardware values were changed. No driver code has been modified in this I2C review.

Before applying the repairs:

1. Map every charger/fuel-gauge I2C call site and determine whether its helper returns a status code or a register value.
2. Verify the exact power-supply callback error conventions and the tree's `power_supply_register()` error-pointer behavior.
3. Repair the IOCV status/history read handling together with the `roop_max >= 3` validation, preserving the driver's intended initialization behavior.
4. Repair charger getter error propagation without returning fabricated charging state.
5. Implement charger probe/remove cleanup with tracked IRQ/workqueue/sysfs/power-supply acquisition and reverse-order unwind.
6. Add focused static assertions and run the audit GitHub Actions build.

### Updated status

- [x] Verified low-level `sm5713_read_reg()`, `sm5713_read_word()`, and `sm5713_bulk_read()` return contracts.
- [x] Confirmed unchecked I2C reads in IOCV history processing.
- [x] Confirmed unchecked I2C reads in charger power-supply getter paths.
- [ ] Map all remaining SM5713 charger/fuel-gauge I2C call sites.
- [ ] Verify power-supply registration and callback error semantics.
- [ ] Repair IOCV read-error handling and history-count bounds.
- [ ] Repair charger getter error propagation.
- [ ] Repair charger probe/remove resource cleanup.
- [ ] Run static checks and GitHub Actions after code repairs.
- [ ] Physical charge/OTG/fuel-gauge/thermal regression testing remains mandatory.


## Continued audit — SM5713 caller and lifecycle cross-check (2026-12-11)

### CI result — Run #19

GitHub Actions run `48831104115` completed with conclusion `success`.
Both the static-audit steps and the permissive One UI Android 12 kernel build,
boot image/ZIP packaging, and artifact upload completed successfully.

Artifact: `mint-a50-audit-permissive-oneui12`
SHA-256: `e7bc22203341cbd88bef7529a0094bfdbbaf2d8bd621a671a14899038d1a5691`

This is a successful Android 12 build only. It does not establish Android 17 /
One UI 9 compatibility or physical-device bootability.

### CONFIRMED — IOCV status and history data are not validated before use

**File:** `drivers/battery_v2/sm5713_fuelgauge.c`, `sm5713_fg_calculate_iocv()`

The function reads `SM5713_FG_REG_END_V_IDX` into `ret` and immediately
interprets its bits without checking whether the I2C read returned a negative
errno. It then uses the low nibble as the history count and only clamps the
upper bound. A zero, one, or two entry count is not rejected even though the
calculation divides by `roop_max - 2` and indexes `roop_max - 1`,
`roop_max - 2`, and `roop_max - 3`. This permits invalid arithmetic and
out-of-bounds/negative indexing. Each voltage/current history read is also
used without checking for a negative error; the CB history loop repeats the
same unchecked-read pattern.

The function is called from `sm5713_fg_reg_init()`, which then applies voltage
calibration and writes the result to `SM5713_FG_REG_IOCV_MAN`. A negative
errno must therefore not be allowed to flow into the register programming
path as if it were a valid voltage. The repair must define and test a safe
initialization failure/fallback contract before changing this path.

### CONFIRMED — charger power-supply getters consume failed reads

**File:** `drivers/battery_v2/sm5713_charger.c`

The low-level byte-read helper returns a negative errno and leaves its output
byte untouched on failure. The following getter paths do not check that
return value before decoding the byte:

- `psy_chg_get_online()` — STATUS1.
- `psy_chg_get_status()` — STATUS1, STATUS2 and STATUS3.
- `psy_chg_get_health()` — STATUS1.
- `psy_chg_get_charge_type()` and `psy_chg_get_present()` — STATUS2.
- `chg_get_input_current_limit()`, `chg_get_charging_current()`,
  `chg_get_topoff_current()`, and `chg_get_regulation_voltage()` — setting
  registers.

The property dispatcher currently assigns these helper return values directly
to `val->intval`; the repair should make the helpers return status separately
from the decoded property value, then propagate the negative errno from
`sm5713_chg_get_property()`. Do not turn a failed read into fabricated
charging, presence, health, or current data.

### CONFIRMED — charger probe/remove resource lifecycle is incomplete

**File:** `drivers/battery_v2/sm5713_charger.c`

Source review confirms:

- Workqueue creation failure returns directly after allocating `charger` and
  initializing its mutex, bypassing cleanup.
- `power_supply_register()` returns a pointer with error-pointer semantics in
  this kernel API; the charger probe checks only for NULL for both supplies.
- The probe requests several IRQs, but the common failure label does not free
  IRQs already acquired.
- Failure and remove paths do not consistently destroy the AICL wake lock,
  cancel delayed work, destroy the workqueue, remove created sysfs attributes,
  and unregister both power supplies.
- The remove function unregisters only `psy_chg`; `psy_otg` and the other
  acquired resources are not unwound there.

The repair must track acquisition state and unwind in reverse order. IRQs
must only be freed after successful requests; the dynamically requested AICL
IRQ and delayed work need their own synchronized teardown.

### CONFIRMED — fuel-gauge probe/remove cleanup is incomplete

**File:** `drivers/battery_v2/sm5713_fuelgauge.c`

The fuel-gauge probe also checks `power_supply_register()` only for NULL rather
than an error pointer. Its remove callback destroys the fuel-alert wake lock
but does not unregister the power supply, free the allocated fuel-gauge and
platform-data objects, free the requested IRQ, cancel delayed work, or remove
the debugfs entry. The exact ownership and initialization conditions for each
resource must be tracked before implementing cleanup.

### Repair order and safety gates

1. Define IOCV invalid-count and I2C-error behavior, including propagation
   through the fuel-gauge initialization result; add focused tests for counts
   0, 1, 2, the valid range, and values above the supported maximum.
2. Convert charger read helpers and property callbacks to explicit errno
   propagation; audit all remaining charger I2C call sites, not just getters.
3. Correct power-supply registration error-pointer handling in charger and
   fuel-gauge probes.
4. Implement tracked, reverse-order probe unwind and synchronized remove for
   charger, fuel gauge, and their IRQ/work/sysfs/debugfs/wakelock resources.
5. Review MFD dummy-I2C-client and IRQ-descriptor cleanup on every core-probe
   failure path.
6. Add static guards for the repaired paths, then validate through GitHub
   Actions on this audit branch.

No SM5713 driver source was modified in this review. No charging-current
limits, voltage thresholds, battery calibration data, or DTBO flashing behavior
were changed. Android 17 compatibility and physical A50 validation remain
unverified.


## SM5713 repair milestone — IOCV validation and error propagation (2026-12-11)

### Code repair committed

Commit: `07a117eb694b47ad8a659b0bd6038cf1e25f5d62`

File: `drivers/battery_v2/sm5713_fuelgauge.c`

The IOCV calculation now:

- Stops immediately when the history-status I2C read fails.
- Rejects LB history counts below 3 or above `FG_INIT_B_LEN` before division or indexing.
- Checks every LB and CB voltage/current history read before decoding or using it.
- Preserves the original history-status word separately so CB ring-index selection does not depend on a later calculation result.
- Propagates IOCV failure through `sm5713_fg_reg_init()` and `sm5713_fg_init()`, preventing a negative errno from being calibrated and written as `IOCV_MAN`.
- Checks AUX status and JIG reserved-register reads on the IOCV initialization path before using their values.

No battery calibration, voltage/current limits, charge programming, or DT data were changed.

### Validation

- [x] Patch committed only to `audit/mint-kernel-audit`.
- [x] Commit diff reviewed for LB/CB read checks, history bounds, and caller propagation.
- [ ] Run static checks and compile after this driver change.
- [ ] Add/run focused IOCV tests for counts 0, 1, 2, 3, supported maximum, above maximum, and injected I2C failures.
- [ ] Review partial fuel-gauge register initialization behavior when IOCV validation fails; do not claim runtime recovery until verified.
- [ ] Physical A50 fuel-gauge and charging regression tests remain required.

### CI baseline

Run #20 (`48833806987`) completed successfully on the documentation-only predecessor commit `7700992e877baace9067f7f2cf3c601f04c27f56`. It validates the existing permissive Android 12 build path, not the IOCV code change. A successful compile for commit `07a117e` is still pending.


## SM5713 charger getter repair — errno propagation (2026-12-11)

### Code repair committed

Commit: `9e4ce4e5a291acd164c0bdd79151ae2ff198d61d`

File: `drivers/battery_v2/sm5713_charger.c`

Converted the nine identified charger getter paths to return status separately from the decoded property value:

- `psy_chg_get_online()`
- `psy_chg_get_status()`
- `psy_chg_get_health()`
- `psy_chg_get_charge_type()`
- `psy_chg_get_present()`
- `chg_get_input_current_limit()`
- `chg_get_charging_current()`
- `chg_get_topoff_current()`
- `chg_get_regulation_voltage()`

Each helper now checks the `sm5713_read_reg()` return value before using the output byte. Multi-register status reads stop at the first failed read. The property dispatcher returns the negative errno rather than publishing a fabricated or uninitialized measurement.

The existing decoded-value logic, health debounce behavior, watchdog kick on successful health reads, status logging, current/voltage conversion formulas, and charge programming limits were preserved.

No battery calibration, charging limits, voltage thresholds, or device-tree values were changed.

### Validation status

- [x] Run #21 completed successfully for the IOCV repair commit.
- [x] Charger getter errno-propagation patch committed on `audit/mint-kernel-audit`.
- [x] Nine getter helper bodies checked for explicit negative-return handling.
- [ ] Static repair guards and full Android 12 compile for charger getter commit.
- [ ] Injected I2C failure tests for each getter and multi-register status read.
- [ ] Audit all remaining SM5713 charger read/write call sites, including setters, IRQ/work paths, register dumps, and probe.
- [ ] Repair charger probe/remove lifecycle with acquisition tracking and reverse-order cleanup.
- [ ] Repair fuel-gauge probe/remove lifecycle and MFD cleanup.
- [ ] Android 17 / One UI 9 compatibility remains unverified.
- [ ] Physical A50 charging, OTG, fuel-gauge, and thermal regression tests remain mandatory.

### Next repair sequence

1. Add focused static guards for all nine getter paths and the dispatcher errno returns.
2. Trigger the audit-branch GitHub Actions build and inspect the actual commit SHA used by the run.
3. Continue the charger lifecycle repair only after the getter commit builds successfully.


## SM5713 charger resource-lifecycle repair — implementation committed (2026-12-12)

### Implementation commits

- `240b7ef15b2ff557d388527c663b29df3bda39cc` — add explicit resource ownership tracking and a shared charger cleanup path.
- `9efd086f834961d8dd0e92011ff1eeae8c051657` — quiesce IRQ handlers before delayed-work cancellation and power-supply teardown.

Both commits are on `audit/mint-kernel-audit`; the branch head was verified as
`9efd086f834961d8dd0e92011ff1eeae8c051657`. The changes are limited to
`drivers/battery_v2/sm5713_charger.c` and
`drivers/battery_v2/include/charger/sm5713_charger.h`.

### Implemented source changes

- Added ownership flags for the six probe-time IRQs, dynamic AICL IRQ,
  delayed work, wake lock, and sysfs attributes.
- Added a common reverse-order cleanup routine for probe failures and remove.
- Replaced NULL-only power-supply registration checks with
  `IS_ERR_OR_NULL()` and `PTR_ERR()` handling.
- Added a guard against repeatedly requesting the dynamic AICL IRQ.
- Removes the created sysfs attribute before tearing down the charger supply.
- Frees only successfully requested IRQs; `free_irq()` synchronizes handlers
  before delayed-work cancellation and state release.
- Cancels delayed AICL work, destroys the initialized wake lock and workqueue,
  clears platform driver data, destroys the mutex, and frees charger state.
- Keeps charger-current limits, charging formulas, voltage thresholds,
  calibration, and device-tree hardware values unchanged.

### Validation status

- [x] Source changes committed to the isolated audit branch.
- [x] Branch head and two-commit diff verified.
- [ ] GitHub Actions static checks and Android 12 build for commit
  `9efd086f834961d8dd0e92011ff1eeae8c051657`.
- [ ] Review any compiler or static-check findings before marking lifecycle
  repair validated.
- [ ] Runtime probe-failure injection and IRQ/work teardown testing.
- [ ] Android 17 / One UI 9 compatibility remains unverified.
- [ ] Physical Galaxy A50 charge, OTG, thermal, and removal/reprobe testing
  remains mandatory.

The latest observed successful CI result is Run #25 for the earlier commit
`830bdd2775b360b127dda528c466f8ae7a995303`; it does not validate these
lifecycle changes. No default-branch commit or pull request was created.


## SM5713 charger lifecycle validation — Run #26 (2026-12-12)

### CI result — exact commit verified

GitHub Actions run `48938400727` (workflow run number 26) completed with
conclusion `success` on commit
`9278bb543ec37ba3908e25a50cca25353b90aae4` on
`audit/mint-kernel-audit`.

All job steps passed, including:

- Shell syntax and ShellCheck error-level validation.
- Existing build regression guards.
- SM5713 charger lifecycle ownership and teardown-order guard.
- AOSP ramdisk staging test.
- Permissive One UI Android 12 kernel compilation.
- Boot image and AnyKernel ZIP packaging.
- Artifact upload.

Artifact: `mint-a50-audit-permissive-oneui12`
Artifact ID: `16601950770`
SHA-256: `ab7dd4fb6b00a6dc37d852b27cf9de176eefd0855ebe39e2a130fd57a45605c9`

The compiler reported two MODPOST section-mismatch warnings. They did not
fail this build, but their symbols and call paths remain an independent
follow-up audit item. This is an Android 12 build only; it does not validate
Android 17 / One UI 9 compatibility or physical-device bootability.

### SM5713 fuel-gauge lifecycle repair — implementation committed

The charger CI gate passed, so the next staged repair was applied to
`drivers/battery_v2/sm5713_fuelgauge.c` and
`drivers/battery_v2/include/fuelgauge/sm5713_fuelgauge.h`.

Implementation commits:

- `41e3fc4f679adb5410f2e3ccfc866186910a383b` — add fuel-gauge resource
  ownership fields.
- `ec683d6c345a0a06eaa81054b41e2e12177bcb6e` — add common resource release,
  power-supply error-pointer handling, and tracked IRQ/work/wake-lock/debugfs
  cleanup.
- `ac8897814725c509d8d186f3cc115a9873034dcd` — release the allocated
  battery-age platform data on error and remove paths.

The implementation now tracks the fuel-alert IRQ, JIG IRQ, delayed work,
wake-lock initialization, and debugfs dentry. A shared release routine
removes debugfs, synchronizes and frees acquired IRQs, cancels delayed work,
unregisters the power supply, and destroys only an initialized wake lock.
The JIG IRQ is requested only once across fuel-gauge reinitialization instead
of being requested again after resets. The power-supply registration path
uses `IS_ERR_OR_NULL()` and propagates `PTR_ERR()`.

No charging limits, fuel-gauge calibration tables, voltage thresholds, or
battery device-tree values were changed.

### Fuel-gauge validation status

- [x] Source and header changes committed to the isolated audit branch.
- [x] Static lifecycle guard added to the audit workflow.
- [ ] GitHub Actions validation and Android 12 compile for the fuel-gauge
  lifecycle changes (Run #30 pending at this documentation update).
- [ ] Probe-failure injection for each acquisition boundary.
- [ ] Runtime IRQ/work cancellation and remove/reprobe validation.
- [ ] Physical A50 fuel-gauge, charging, OTG, and thermal regression tests.
- [ ] Android 17 / One UI 9 compatibility remains unverified.

### Next audit sequence

After Run #30, inspect the exact commit SHA, every static guard, compiler
output, and uploaded artifact. If it passes, continue with the SM5713 MFD
core's dummy-I2C-client, IRQ descriptor, GPIO, and IRQ-init unwind paths.
Do not change charging behavior or make an unverified DTBO/partition change.


## SM5713 MFD core and IRQ lifecycle repair — implementation staged (2026-12-12)

### CI baseline — Run #32

Run `48945638461` completed successfully on commit
`687fb19a33d52b70c954bdde80e74a88d96f69c7`. The corrected fuel-gauge
lifecycle guard, charger lifecycle guard, AOSP ramdisk staging, permissive
Android 12 kernel compilation, package generation, and artifact upload all
passed. Artifact `mint-a50-audit-permissive-oneui12` was uploaded with
SHA-256 `b2f609baf92a1344f424b7186348aa4b68879c16ad9178d370e9170c939b17d`.

This validates the legacy Android 12 CI build only. Android 17 / One UI 9
compatibility and physical-device operation remain unverified.

### Source-confirmed MFD lifecycle defects

Files: `drivers/mfd/sm5713_core.c`,
`drivers/mfd/sm5713-irq.c`, and
`include/linux/mfd/sm5713-private.h`.

- The core allocates a contiguous nested-IRQ descriptor range before checking
  the interrupt GPIO. The no-GPIO path clears `irq_base` without releasing
  the allocated descriptors.
- IRQ initialization did not validate the result of `gpio_to_irq()` or
  `gpio_direction_input()`.
- A failed GPIO request or parent threaded-IRQ request could leave the IRQ
  mutex and allocated nested descriptors without a common unwind.
- The parent IRQ was freed based on a nonzero IRQ number rather than explicit
  successful-request ownership.
- Fuel-gauge and MUIC dummy I2C client creation results were not checked
  before client-data assignment and register access.
- Early fuel-gauge/MUIC setup failures could bypass unregistering dummy clients
  already created. Fuel-gauge ID validation also used an unsigned comparison
  that obscured the negative-errno case.

### Repair staged

The MFD core now records nested descriptor ownership, checks dummy-client
creation, unwinds only clients that were successfully created, and clears the
parent I2C client data before releasing the core state. IRQ teardown now tracks
the parent IRQ request, nested descriptor allocation, and IRQ mutex
initialization independently. GPIO-to-IRQ mapping and GPIO direction errors
are propagated, and all IRQ-init failures use the common release path.

No charge-current/voltage limits, fuel-gauge calibration, DT hardware values,
or SELinux defaults were changed.

### Validation status

- [x] Run #32 fuel-gauge lifecycle and Android 12 compile gate passed.
- [x] MFD core and IRQ lifecycle source changes staged on the audit branch.
- [x] Dedicated CI ownership/unwind guard added.
- [ ] Review generated patch and whitespace checks.
- [ ] GitHub Actions static guards and Android 12 compile for the MFD changes.
- [ ] Probe-failure injection for dummy-client, GPIO, descriptor, and parent-IRQ
  acquisition boundaries.
- [ ] Physical A50 interrupt, charger, fuel-gauge, MUIC, OTG, and thermal
  regression testing.
- [ ] Android 17 / One UI 9 compatibility remains unverified.

The MFD changes are not considered validated until the next Actions run passes.


## SM5713 MFD validation — Run #33 passed; PM and I2C follow-up (2026-12-12)

### Run #33 — exact result and artifacts verified

GitHub Actions run `48947050432` (workflow run #33) completed with
conclusion `success` on audit branch `audit/mint-kernel-audit`, commit
`f96f8f6bc32cc2184ea1fc3947ce75979a3833ee`.

All 11 substantive steps passed, including the charger, fuel-gauge, and MFD
lifecycle guards, AOSP ramdisk staging, Android 12 kernel compilation,
boot-image/package generation, and artifact upload.

Artifact `mint-a50-audit-permissive-oneui12`, ID `16605467334`, was
downloaded and independently checked. Its SHA-256 is
`25c3666de60b28c0c4bb89a5a44071ee45366368b64467ed824f1b3ab912bff1`.
The archive contains `out/boot.img` and
`out/MintBeta-33.A12.OneUI4-Permissive_A50.CI.zip`.
The inner ZIP contains the kernel `Image`, `dtb.img`, AnyKernel installer,
and AOSP/One UI ramdisk payloads. The boot image is recognized as an Android
boot image with 2048-byte page size and permissive SELinux command line.

Inner SHA-256 values:
- boot.img: `3169ec754abc07bbdd5c93c3b5e56e0bac8bd65f979f5fb2df301ad0081e4405`
- kernel ZIP: `a7a2059c21c3d562bb1ec434143251067d99d07d76eaeb820416fbc0d95546dd`

This proves artifact integrity and package structure, not device installation,
bootability, or runtime behavior.

### Compiler findings

The build emitted defconfig override warnings (including KNOX_NCM,
DEBUG_KERNEL, and ALWAYS_PERMIT), device-tree compiler warnings, and two
MODPOST section mismatches. The MODPOST output did not identify the symbols;
a diagnostic build with CONFIG_DEBUG_SECTION_MISMATCH=y is still required
to attribute them. Do not dismiss them as harmless based only on successful
linking.

### Follow-up defects confirmed by source review

- The no-parent-IRQ path can leave `irq_requested` false, but suspend/resume
  and hibernation freeze/restore previously called disable_irq/enable_irq
  unconditionally. These callbacks must act only when the parent IRQ was
  successfully requested.
- `sm5713_bulk_read()` treated every non-negative SMBus block-read result as
  success. The API returns the number of bytes read; a short positive transfer
  could therefore be reported as a successful full read to the IRQ thread.
- The A50 common device tree declares `sm5713,irq-gpio = <&gpa2 2 0>`.
  No DT GPIO, charger current/voltage limit, calibration, or SELinux setting
  is being changed in this follow-up.

### Follow-up repair committed for validation

The next commit adds:
- `irq_requested` guards around parent IRQ wake/disable/enable operations in
  suspend, resume, freeze, and restore.
- Exact byte-count validation for SM5713 SMBus block reads, returning
  `-EIO` for a short positive transfer while preserving negative bus errors.
- CI source guards for both behaviors.

### Remaining validation

- [ ] Run #34 static guards and Android 12 compilation.
- [ ] Inspect Run #34 compiler output and artifact/checksum.
- [ ] Identify both MODPOST section-mismatch symbols using a diagnostic build.
- [ ] Complete caller-by-caller review of SM5713 read/write error handling.
- [ ] Probe-failure injection for dummy-client, GPIO, descriptor, and IRQ
  acquisition boundaries.
- [ ] Physical Galaxy A50 interrupt, charger, fuel-gauge, MUIC, OTG, and
  thermal regression tests.
- [ ] Android 17 / One UI 9 compatibility remains unverified.

No default-branch commit, pull request, force push, DTBO write, charging-limit
change, or SELinux-default change was made.


## SM5713 MUIC and fuel-gauge I2C error propagation — repair staged

### Run #34 — verified completion

GitHub Actions run `48948632984` (workflow run #34) completed with
conclusion `success` on `audit/mint-kernel-audit`, commit
`e01de07f0e09a8d4eaaaabd081f682152ff65592`.

The single workflow job completed successfully. All substantive steps passed,
including the charger, fuel-gauge, MFD lifecycle guards, Android 12 kernel
compilation, and artifact upload.

Artifact `mint-a50-audit-permissive-oneui12`, ID `16605769042`, was
uploaded at 41,226,653 bytes. GitHub reports SHA-256
`6024999057a7a48b0add0487ac10d57c72550042074c7bb9bae6e522aee2b433`.
Independent download and archive inspection are still required.

### Additional source findings

At the Run #34 branch HEAD, source review confirmed:

- `sm5713_i2c_read_byte()` stored the status from `sm5713_read_reg()`
  in an unsigned byte and tested that byte for a negative value. This made
  the negative-error test ineffective.
- `sm5713_i2c_write_byte()` retried indefinitely on persistent write errors.
  Its attempted negative check also used an unsigned byte readback.
- `sm5713_get_device_id()` returned `unsigned int` even though its source
  I2C read can return a negative errno. Its caller's negative check was
  therefore ineffective.

### Repair staged for CI

The MUIC read helper now keeps I2C status in an `int`, retries a bounded
number of times, returns a negative errno on failure, and returns the register
byte only on success.

The MUIC write helper now bounds retries and preserves the final negative
I2C error rather than looping indefinitely.

The fuel-gauge device-ID helper now returns `int`, propagates read errors
before updating the cached device ID, and preserves successful device-ID
values and calibration behavior.

A dedicated CI regression guard covers these changes. No charging-current
or voltage limits, fuel-gauge calibration, DT hardware values, or SELinux
defaults are changed.

### Validation still required

- [ ] MUIC/fuel-gauge source guard and shell checks.
- [ ] Android 12 compilation and artifact upload for this repair.
- [ ] Identify the two outstanding MODPOST section-mismatch symbols using
  a diagnostic build.
- [ ] Complete the remaining SM5713 I2C caller audit, separating critical
  initialization/measurement operations from best-effort accesses.
- [ ] Probe-failure injection and physical Galaxy A50 regression testing.
- [ ] Android 17 / One UI 9 compatibility remains unverified.

No default-branch commit, pull request, force push, charging-limit change,
DTBO write, or SELinux-default change was made.


## Run #35 — MUIC/fuel-gauge I2C repair CI and artifact verification

GitHub Actions run `48949838651` (#35) completed successfully on
`audit/mint-kernel-audit`, commit
`c8be6abbeddb0f6a31e4182992d63d9af9d50bbd`.

All 12 job steps passed, including the MUIC/fuel-gauge I2C error-propagation
guard, Android 12 kernel compilation, and artifact upload.

Artifact `mint-a50-audit-permissive-oneui12`, ID `16606886071`, was
downloaded and independently verified:
- Outer artifact size: 41,264,860 bytes.
- Outer artifact SHA-256:
  `0106b0abcbfba3e8be6f34c99547a6774efe601bdeda8f6ff1b3c20166957c72`.
- Outer ZIP integrity test passed.
- Kernel installer ZIP:
  `MintBeta-35.A12.OneUI4-Permissive_A50.CI.zip`, 22,212,179 bytes,
  SHA-256 `5df002e8f9720a4087d8ae4a793a490bd4571375b92a9392b7e0891e3966d797`.
- Inner installer ZIP integrity test passed. It contains the kernel Image,
  DTB, AnyKernel installer, and One UI/AOSP ramdisk payloads.
- Boot image: 44,333,056 bytes, recognized as Android boot image with
  2048-byte page size and permissive SELinux command line.
- Boot image SHA-256:
  `35e2fd6123ef9db77ba4a1135d6fd4432145b46d38e506703ef633a36ddbb2cb`.

These checks establish archive integrity and image format, not device
bootability or runtime reliability.

### Run #35 compiler findings

The compiler emitted defconfig override warnings for KNOX_NCM, DEBUG_KERNEL,
and ALWAYS_PERMIT, plus a MODPOST warning reporting two section mismatches.
The normal build log does not identify the mismatched symbols. The build
completed and produced the boot image, but the mismatches remain unresolved.

### Run #36 diagnostic gate

The next audit-only workflow revision adds:
- A complete source-line inventory of SM5713 I2C helper references under
  `drivers/` and `include/`, to support manual caller-by-caller review.
- `CONFIG_DEBUG_SECTION_MISMATCH=y` appended only to the CI workspace's
  One UI config fragment before the diagnostic build. This does not modify
  the committed kernel configuration.
- Android 12 compilation with MODPOST diagnostics enabled.

The next review must identify both mismatch symbols and classify each
SM5713 I2C caller as critical (probe, initialization, measurement, IRQ,
state transition) or best-effort (debug/telemetry), checking that negative
errno values are never treated as register data or silently discarded.

### Remaining validation

- [ ] Run #36 diagnostic compilation and identify both section mismatches.
- [ ] Manually inspect every inventoried SM5713 I2C caller and repair only
  confirmed error-handling defects.
- [ ] Add regression guards for confirmed caller defects.
- [ ] Probe-failure injection and physical Galaxy A50 regression testing.
- [ ] Android 17 / One UI 9 compatibility remains unverified.

No default-branch commit, pull request, force push, charging-limit change,
DTBO write, or SELinux-default change was made.


## MODPOST section-mismatch repair — Run #38 diagnosis and follow-up

### Diagnostic baseline — Run #38

GitHub Actions run #38 completed successfully on audit branch
`audit/mint-kernel-audit`, commit `e695134e2307a989fcf399d78be276fdac3a9d21`.
The diagnostic Android 12 build exposed two MODPOST section/lifetime
mismatches. The source inventory attributed them to the exported symbols
`cmucal_get_sfr_node` and `ra_init`.

### Confirmed lifetime analysis

**`drivers/soc/samsung/cal-if/cmucal.c` — `cmucal_get_sfr_node`**

The function was marked `__init` while also exported with
`EXPORT_SYMBOL_GPL`. Its in-tree call sites are in the clock/RA
initialization path. The export advertises a callable symbol beyond init,
so the function's init-only lifetime is inconsistent with the exported
interface.

**Repair:** remove `__init` from `cmucal_get_sfr_node()` and retain its
GPL export. This preserves the exported API and makes the implementation
resident for the lifetime implied by that export.

**`drivers/soc/samsung/cal-if/ra.c` — `ra_init`**

The function is marked `__init`, and its only identified in-tree caller is
`ra_init()` from `vclk_initialize()`, which is also marked `__init`.
The function performs one-time address mapping and clock-register setup.
Keeping it init-only is appropriate; making it resident would risk exposing
references to other init-only routines/data.

**Repair:** retain `__init` on `ra_init()` and remove
`EXPORT_SYMBOL_GPL(ra_init)`. The in-tree declaration in `ra.h` remains
for the init-time caller. This intentionally removes the external-module
export of `ra_init`; the repository source inventory found no other
in-tree consumer. Any out-of-tree module that depended on this undocumented
init-only export would need to stop using it. Do not restore the export
without a reviewed non-init API/lifetime design.

### Regression guards and validation

The audit workflow now checks that:
- `cmucal_get_sfr_node()` is non-init and remains GPL-exported.
- `ra_init()` remains init-only and is no longer exported.
- `ra.h` retains the in-tree declaration.
- `vclk_initialize()` remains init-only and is the in-tree caller.

No clock rates, PLL programming, SFR mappings, device-tree values, charging
behavior, DTBO handling, or SELinux defaults are changed by this repair.

### Run #39 validation gate

- [x] Confirmed Run #38 diagnostic baseline and source causes.
- [x] Applied the two distinct section-lifetime repairs on the audit branch.
- [x] Added CI source guards for both repairs and the init-only caller.
- [x] Updated this audit log.
- [ ] Run #39 static guards and Android 12 diagnostic compilation.
- [ ] Confirm both prior MODPOST section-mismatch warnings are absent.
- [ ] Review any new compiler/MODPOST warnings rather than assuming the
  original two were the only issues.
- [ ] Inspect the generated artifact and checksums if the build succeeds.
- [ ] Physical Galaxy A50 boot and runtime validation remain outstanding.
- [ ] Android 17 / One UI 9 compatibility remains unverified.

This source repair is not considered build-validated until the fresh Actions
run completes successfully and its MODPOST output is checked. No default
branch was modified, no pull request was opened, and no force push was used.

## Run #39 — MODPOST repair build and artifact audit (2026-12-12)

### Exact GitHub Actions result

Run #39 (48972842244) completed with conclusion success on audit/mint-kernel-audit,
commit 817a50beb1831849e6b2434948837f1f877d4e07.

The workflow job completed successfully. The dedicated MODPOST lifetime guard
passed, Android 12 / One UI compilation completed, and artifact upload succeeded.
The build log contains MODPOST vmlinux.o and MODPOST 0 modules; neither of the
two previously diagnosed section mismatch warnings appeared in the complete job log.

The build is kernel 4.14.357, Android 12, One UI variant, A50 target.
The CI log reports KernelSU-enabled: false. This is not a KernelSU-enabled build.

### Artifact inspection

Artifact mint-a50-audit-permissive-oneui12, ID 16616358086, was downloaded.
GitHub's artifact SHA-256 is
a84d6e3f65b912e513ca2dd42389216d21f648233a495c4c862fc53d99ed858f.
The downloaded ZIP passed unzip -t.

The artifact contains out/boot.img and
out/MintBeta-39.A12.OneUI4-Permissive_A50.CI.zip.

- boot.img SHA-256:
  e757c8007b94fc8e812a9a87ec6cf615daf44587a5eef2780e5b2273bfba5b94
- Installer ZIP SHA-256:
  e6369753b137d4d94d6c91568ea8ca90f6304d61fd2207768c82469a316286f4

Both archives passed integrity checks. The boot image is recognized as an
Android boot image with 2048-byte page size, board identifier
SRPRL05B007KU, Android version metadata 12.0.0, security patch metadata
2022-09, and command line androidboot.selinux=permissive loop.max_part=7.

The installer ZIP contains the kernel Image, DTB, AnyKernel installer,
ramdisk payloads, and support files. Its AnyKernel script targets the A50
boot partition and calls flash_generic dtb; it does not call a DTBO flashing
operation. The installer package contains dtb.img, not dtbo.img. The Run #39
commit changed the workflow, audit log, cmucal.c, and ra.c; it did not modify
tracked DTB/DTBO source files.

These checks establish artifact integrity and metadata, not device bootability,
installation safety, or runtime behavior. Do not install this artifact as a
substitute for the pending device-compatibility review.

### Configuration audit gap discovered

The workflow's artifact upload list included hidden root-level .config, but
include-hidden-files: false caused GitHub to omit it. The actual downloaded
artifact contains only the two files listed above. Therefore the final resolved
Kconfig state could not be independently inspected from Run #39's artifact.

The build log also records Kconfig override warnings for KNOX_NCM, DEBUG_KERNEL,
DEBUG_SECTION_MISMATCH, and ALWAYS_PERMIT, including ALWAYS_PERMIT changes
choice state. These did not fail the build, but the final resolved values must
be captured before deciding which warnings are expected and which merit cleanup.

### Run #40 gate

- [x] Verify exact Run #39 commit, job and successful step results.
- [x] Download and integrity-test the outer artifact and installer ZIP.
- [x] Verify boot image format, page size, board metadata and command line.
- [x] Confirm the two original MODPOST section mismatch warnings are absent.
- [x] Confirm Run #39 did not modify tracked DTB/DTBO source files.
- [ ] Export the final resolved .config under a non-hidden artifact name.
- [ ] Add a checksum manifest for boot image, installer and resolved config.
- [ ] Assert essential A50, Exynos9610, SM5713, ZRAM/LZ4 and permissive
  configuration values against the resolved config.
- [ ] Review the Kconfig override warnings using the captured final config.
- [ ] Complete source-level clock, charger, MUIC and fuel-gauge regression
  review; the successful compile is not a hardware runtime test.
- [ ] Physical Galaxy A50 boot/runtime validation remains outstanding.
- [ ] Android 17 / One UI 9 compatibility remains unverified.

No default-branch commit, pull request, force push, DTBO modification,
charging-setting change, or SELinux-default change was made.


## Run #40/#41 — resolved configuration and artifact audit (2026-12-12)

### Verified CI baseline

Runs #40 and #41 completed successfully on `audit/mint-kernel-audit`.
Run #41 commit: `0c1bb163c467608d43747c099d3128eb19dd3814`.
Its parent is Run #40 commit `44ea674dfe6f50d0f11a4b92b6297a12f45d75c4`.

Run #41 completed the static guards, Android 12 permissive One UI build,
resolved configuration export/validation, and artifact upload. The resolved
`out/kernel.config` is now uploaded under a non-hidden filename, closing the
Run #39 configuration-artifact omission.

The downloaded Run #41 artifact was reported with matching GitHub outer
artifact digest, valid ZIP structure, and independently matching SHA-256
values for boot.img, installer ZIP, and kernel.config. This validates the
downloaded files' integrity, not hardware compatibility.

### Resolved configuration

The actual exported config was inspected and the 12 required checks passed:
ARM64, Exynos, Exynos9, Exynos9610 ACPM, Samsung battery V2, SM5713 charger,
SM5713 MUIC, ZRAM, LZ4 compression, SELinux, ALWAYS_PERMIT, and
DEBUG_SECTION_MISMATCH. ALWAYS_PERMIT remains intentional for this development
target; do not change the SELinux default as part of this audit.

### Checksum manifest correction required

The workflow currently writes entries such as `out/boot.img` into
`out/SHA256SUMS`. GitHub artifact extraction places the selected files at
the archive root, so these paths are not directly usable after extraction.

**Run #42 repair:** generate the manifest from inside `out/`, using
`boot.img`, the installer ZIP basename(s), and `kernel.config`. This makes
the manifest directly verifiable from the extracted artifact root. A fresh CI
artifact must confirm this; source correction alone is not validation.

### DTB compiler warning inventory

Run #41's complete build log includes DTC warnings in the Exynos9610 DT
compilation, including `unit_address_vs_reg`, `reg_format`, and
`avoid_default_addr_size`. The log reports examples in reserved-memory,
debug-snapshot, camera sensor-mode, touchscreen I2C, and SPI touchscreen
overlay nodes. These warnings are kept separate from Kconfig and MODPOST.

No DTB/DTBO source or installer behavior is changed in Run #42 solely to
silence warnings. Each warning must be mapped to its source node and checked
against the relevant parent address/size-cell declarations and overlay
binding before any repair. A warning may be legacy schema/style debt, but
`reg_format` can also indicate an actual cell-width mismatch; it must not be
dismissed without that inspection.

### SFR table lifetime — corrected analysis and repair

The Run #41 source inventory found only in-tree callers of
`cmucal_get_sfr_node()` in `drivers/soc/samsung/cal-if/ra.c`. They are
inside init-time helpers and `ra_init()`. The Exynos9610 definitions of
`cmucal_sfr_block_list`, `cmucal_sfr_list`, and
`cmucal_sfr_access_list` are all marked `__initdata`.

The prior Run #38/#39 repair removed `__init` from
`cmucal_get_sfr_node()` but retained its GPL export. That made the lookup
function resident while the arrays it returns pointers into are discarded
after init. This leaves a lifetime mismatch for any post-init caller of the
exported API. The previous MODPOST fix therefore was incomplete from the
data-lifetime perspective.

**Run #42 repair:** make `cmucal_get_sfr_node()` init-only again, remove its
GPL export because no in-tree non-init consumer exists, and annotate its
header declaration consistently. Keep the three SFR tables in `__initdata`.
This preserves their intended one-time initialization lifetime and avoids
retaining several large static tables permanently. The workflow guard now
checks the function/declaration lifetime, absence of the export, and all
three init-only data definitions. Android 12 build and MODPOST validation
must pass before this repair is considered validated. External modules relying
on this export would need a separately designed resident API; do not expose
pointers to init-only storage.

### SM5713 review status

Run #41's static guards passed for charger resource ownership and reverse
cleanup, fuel-gauge resource cleanup, MFD/IRQ lifecycle, and MUIC/fuel-gauge
I2C error propagation. These are source-regression checks, not probe-failure
injection or physical charging tests. Do not alter charging voltage/current
limits, fuel-gauge calibration, or thermal policy in this audit.

### Run #42 acceptance gates

- [x] Confirm Run #41 branch head and successful job/step records.
- [x] Inspect the actual SFR table definitions and in-tree lookup call sites.
- [x] Identify that the exported resident lookup could return pointers into
  `__initdata` arrays.
- [ ] Verify checksum manifest paths in a fresh uploaded artifact.
- [ ] Verify the corrected SFR lifetime guard and Android 12 MODPOST build.
- [ ] Map each DTC warning to its exact DTS/DTSI source and parent cell
  declarations; no blanket warning suppression.
- [ ] Continue manual SM5713 caller/error-path review and test on hardware.
- [ ] Physical Galaxy A50 boot/runtime validation remains outstanding.
- [ ] Android 17 / One UI 9 compatibility remains unverified.

No protected baseline or default branch changes, pull request, force push,
DTB/DTBO modification, DTBO partition write, charging-setting change, or
SELinux-default change is authorized or performed by this audit.


## Run #42 — successful build, SFR lifetime and artifact re-audit (2026-12-12)

### GitHub Actions result

Run #42 (48988328015) completed with conclusion `success` on
`audit/mint-kernel-audit`, commit
`1d764dfebb06531c5a6fefe16c5bd578b7f99f10`. All 17 substantive workflow
steps passed, including the SFR lifetime guard, Android 12 / One UI build,
resolved configuration export, and artifact upload.

### Fresh artifact verification

Artifact `mint-a50-audit-permissive-oneui12`, ID `16623386094`, was
downloaded. GitHub's published outer SHA-256 digest
`ef28370a8fd43a18e91625c07e481bd788ef526dfe90eff4add1916201133bc9`
matches the independently calculated digest of the downloaded ZIP. The ZIP
passes `unzip -t` and contains the installer, `boot.img`, `kernel.config`,
`kernel-config-summary.txt`, and `SHA256SUMS`.

The corrected checksum manifest now uses paths relative to the extracted
artifact root. All three manifest entries independently pass `sha256sum -c`:

- `boot.img`: `4eccab3d9246901f060ea0f030097cdacbc07b1b8a9601829950a39818f13fc9`
- `MintBeta-42.A12.OneUI4-Permissive_A50.CI.zip`:
  `ec36c47516aab79dcb6850dee22ed8906e671f59680d1dc1b2318a2090b01788`
- `kernel.config`:
  `a71013c50753f1f9ee753167c5d3e8ade1551bd6c908aebff293e0f3be0fe1b3`

The outer artifact digest and the three inner file hashes are distinct
integrity checks. The checksum-manifest path defect is closed.

### Resolved configuration and boot header

The fresh `kernel.config` retains all 12 required settings: ARM64, Exynos,
Exynos9, Exynos9610 ACPM, Samsung battery V2, SM5713 charger, SM5713 MUIC,
ZRAM, LZ4, SELinux, ALWAYS_PERMIT, and DEBUG_SECTION_MISMATCH. Additional
confirmed values include `CONFIG_KNOX_NCM=y`, `CONFIG_DEBUG_KERNEL=y`,
and `# CONFIG_ALWAYS_ENFORCE is not set`.

The boot image begins with `ANDROID!`, reports a 2048-byte page size,
42,823,696-byte kernel payload, 1,504,768-byte ramdisk, board identifier
`SRPRL05B007KU`, and command line
`androidboot.selinux=permissive loop.max_part=7`. These are format and
metadata checks only; they do not establish successful boot on an A50.

### SFR lifetime correction — build validated

The Run #42 guard confirms `cmucal_get_sfr_node()` is `__init`, its
GPL export is absent, and the header declaration matches. All three
Exynos9610 SFR tables remain `__initdata`. The complete build reached
`MODPOST vmlinux.o` and `MODPOST 0 modules`; the SFR lifetime guard passed.
This validates the in-tree Android 12 build path. Removing the export is an
intentional API change for out-of-tree consumers; do not re-export a function
that returns pointers to reclaimed init memory.

### Device-tree warning inventory — still open

The Run #42 build log still contains DTC warnings. The three distinct
`reg_format` cases are:

- Camera overlay `sensor3-ch-mode0`: 64-byte `reg` payload interpreted
  using inherited `#address-cells = 2` and `#size-cells = 1`, while the
  sensor-mode entries are pairs of 32-bit address/size cells.
- Touchscreen I2C overlay node `tc3xxk@20`: 4-byte `reg` payload under
  inherited 2/1 cell interpretation.
- SPI touchscreen overlay node `etspi-spi@0`: 4-byte `reg` payload under
  inherited 2/1 cell interpretation.

The overlay log also reports `avoid_default_addr_size` for the camera,
I2C, and SPI fragments. This is evidence of inherited/default cell
assumptions, not proof that the runtime overlay target bus uses those cell
widths. The `unit_address_vs_reg` warnings include many reserved-memory,
debug-snapshot, coresight, and overlay nodes; the raw count is inflated by
repeated DTB/DTBO compilations and must not be treated as a count of unique
defects.

No DTB/DTBO source, overlay target, charger node, or flashing behavior was
changed. Before any source repair, identify the exact overlay source files,
their target labels, and the target controller's declared cell widths. A
warning-only cleanup must not alter bus addresses, camera sensor mode
registers, touchscreen addressing, or charging behavior.

### SM5713 IOCV history guard — Run #43

Manual inspection confirms `sm5713_fg_calculate_iocv()` extracts the lower
history count from `history_status`, rejects counts below 3 or above
`FG_INIT_B_LEN` with `-EINVAL`, and performs the history loop only after
the bounds check. Four local buffers are sized to `FG_INIT_B_LEN + 1`.

Run #43 adds a CI source-regression guard for the four buffer dimensions,
both count bounds, fail-closed return, and validation-before-loop ordering.
This is a static source guard, not runtime fault injection or a physical
fuel-gauge test. No calibration or charging values are changed.

### Updated acceptance gates

- [x] Run #42 successful workflow and all substantive steps.
- [x] Corrected checksum manifest verified against fresh artifact.
- [x] Outer artifact digest independently matched.
- [x] All three inner manifest checksums independently matched.
- [x] Resolved configuration independently inspected.
- [x] Boot image format and metadata inspected.
- [x] SFR lifetime guard and MODPOST build passed.
- [x] IOCV history bounds manually inspected; CI regression guard added for Run #43.
- [ ] Identify exact DTS/overlay source files and target bus cell widths for the three `reg_format` cases.
- [ ] Complete manual SM5713 I2C caller/error-path review and runtime testing.
- [ ] Physical Galaxy A50 boot/runtime validation remains outstanding.
- [ ] Android 17 / One UI 9 compatibility remains unverified.

No default/protected branch changes, pull request, force push, DTB/DTBO
modification, DTBO partition write, charging-setting change, or SELinux
default change was performed or authorized.


## Run #45 — IOCV guard validation and next source-audit mapping (2026-12-13)

### GitHub Actions result

Run #45 (ID `49004928541`) completed with conclusion `success` on
`audit/mint-kernel-audit`, commit
`54b7c0ace4212cc3213e70a78df201d9f65f0855`. The workflow job
`Static audit and permissive OneUI build` completed successfully. The
corrected IOCV regression-guard boundary parser was included in this run.

The workflow log confirms the source guards, Android 12 permissive One UI
build, resolved configuration validation, and artifact upload completed.
This is an Android 12 / One UI build of the Linux 4.14.357 source, not an
Android 17 build and not a physical-device boot test.

### Artifact verification record

The Run #45 artifact was reported as independently verified:

- Artifact ID: `16630118082`
- Published/downloaded ZIP size: `41,301,824` bytes
- Outer SHA-256:
  `cc9bf2074acd23858a31d562fbe1352b53971607f28c94c6d4fc06989150a3c4`
- Inner manifest checks: `boot.img`, installer ZIP, and `kernel.config`
  all reported passing.

The resolved configuration retains the required A50/Exynos9610, SM5713,
ZRAM/LZ4, SELinux and intentional `CONFIG_ALWAYS_PERMIT=y` settings.
The Kconfig override warnings for `KNOX_NCM`, `DEBUG_KERNEL`,
`DEBUG_SECTION_MISMATCH`, and `ALWAYS_PERMIT` remain visible and are not
suppressed. The `ALWAYS_PERMIT` choice-state warning requires explicit
review of the configuration composition; permissive mode remains intentional
for this development target.

### Device-tree warning source mapping — source files identified, no edits

The Run #45 DTC output identifies the SPI warning as
`/fragment@46/__overlay__/etspi-spi@0` in the generated A50 overlay.
Source inspection maps it to:

- `arch/arm64/boot/dts/samsung/exynos9610-a50_fingerprint_00.dtsi`,
  `&spi_7`, child `etspi-spi@0`, with `reg = <0>`.
- The file is included by
  `exynos9610-a50_swa_open_00.dts`; the compiler emits
  `exynos9610-a50_swa_open_00.dtbo`.

The I2C grip node maps to
`arch/arm64/boot/dts/samsung/exynos9610-a50_common.dtsi`,
`i2c@20/tc3xxk@20`, where the node currently declares
`reg = <0x20>`. The camera-mode node maps to
`arch/arm64/boot/dts/samsung/exynos9610-a50_camera.dtsi`,
`sensor3_ch_mode0`, whose `reg` property contains eight 32-bit
address/size pairs.

These source mappings close the filename/fragment-identification gap, but
they do not yet justify a DT source edit. Confirm the effective parent bus
cell declarations and overlay target semantics against the base Exynos9610
tree before changing any `#address-cells`, `#size-cells`, `reg`, or
overlay target. Do not change sensor register data, touchscreen addresses,
SPI chip-select configuration, or hardware behavior merely to silence DTC.

### SM5713 I2C caller audit — additional error-propagation risks identified

The Run #45 workflow's symbol inventory is useful for navigation but is not
a semantic caller audit. Initial manual inspection found critical paths that
log negative read errors but continue using the negative errno as register
data:

- `drivers/muic/sm5713-muic.c`: `sm5713_set_afc_ctrl_reg()` reads
  `SM5713_MUIC_REG_CNTL`, logs a negative result, then continues to build
  and potentially write `reg_val` from that result.
- `drivers/muic/sm5713-muic-afc.c`: `sm5713_set_afc_ctrl_reg()`
  similarly continues bit operations after a failed `AFCCNTL` read.
- `drivers/muic/sm5713-muic-afc.c`: `muic_get_vbus_value()` and
  AFC/QC20 state paths consume multiple byte-read results in voltage
  arithmetic, bit tests, and register writes without consistently failing
  closed on negative errno.
- `drivers/muic/sm5713-muic.c`: additional paths around VBUS measurement,
  interrupt masks, manual-switch control, and register dumps require
  caller-by-caller classification.

These are source-level error-propagation risks because the byte-read helper
returns a negative errno on exhausted I2C retries. The complete call graph,
including IRQ/workqueue context and best-effort diagnostic-only callers,
still needs review. Do not change charging limits, AFC voltage policy,
fuel-gauge calibration, or register sequences as part of this work.

### Run #46 acceptance gates

- [x] Record Run #45 successful workflow and corrected IOCV guard validation.
- [x] Record Run #45 artifact/checksum verification results.
- [x] Map camera, I2C grip, and SPI fingerprint DTC warning nodes to source files.
- [ ] Confirm effective target-parent cell widths and overlay semantics before any DT repair.
- [ ] Complete SM5713 I2C caller classification and negative-errno propagation audit.
- [ ] Review the four Kconfig override warnings against the final resolved config and source fragment ordering.
- [ ] Update this log with confirmed findings before any source repair.
- [ ] Any proposed source repair must have a narrow regression guard and a fresh Android 12 Actions build.
- [ ] Physical Galaxy A50 testing remains outstanding.
- [ ] Android 17 / One UI 9 compatibility remains unverified.

No kernel source, device-tree source, installer, charging policy, or SELinux
default was changed for this Run #45 record. No protected/default branch was
modified; no pull request, force push, DTBO partition write, or flashing was
performed.

## Run #47 — SM5713 semantic caller audit and repair specification (2026-12-13)

### Baseline and scope

Run #47 starts from Run #46 HEAD
4c8c2856d5d292c58843aea921182145ec4a3f04 on
audit/mint-kernel-audit. Its parent remains the Run #45 baseline
54b7c0ace4212cc3213e70a78df201d9f65f0855. The Run #46 Actions
workflow (Mint Audit - Static Checks and A50 Build, run
49017008981) completed successfully.

The repository default branch is ultimate-a50. Every Run #47 write is
explicitly scoped to audit/mint-kernel-audit.

The semantic review covered the shared MFD I2C helpers, MUIC byte wrappers,
AFC/QC20 state machine, charger, charger-oper state machine, fuel gauge,
MFD IRQ fan-out, Type-C/PD register layer, and SM5713 FLED/RGB LED callers.
The camera flash integration file and the separate Type-C policy/PD message
files contain no direct calls to the audited register helper families; the
Type-C PHY access is concentrated in sm5713_typec.c.

This is a source-level contract and caller audit. It is not I2C fault
injection, an IC datasheet qualification, a charging test, or a physical
Galaxy A50 test.

### Verified helper contracts

drivers/mfd/sm5713_core.c establishes these contracts:

| Helper | Success | Failure / caller obligation |
| --- | --- | --- |
| sm5713_read_reg() | 0; byte written through dest | Negative errno; dest must not be consumed |
| sm5713_read_word() | Register word returned directly, including valid zero | Negative errno; test < 0, not == 0 |
| sm5713_write_reg() | Non-negative SMBus result | Negative errno |
| sm5713_write_word() | 0 | Negative errno |
| sm5713_bulk_read() | 0 only when the full requested byte count is read | Negative errno or -EIO on short read |
| sm5713_update_reg() | Non-negative result | Negative errno; initial read is checked before any derived write |

The shared byte/word helpers retry the underlying SMBus operation three
times. sm5713_update_reg() is a positive pattern to preserve: it does not
construct or write a new value if its prerequisite read fails.

The MUIC wrapper contract in drivers/muic/sm5713-muic.c is distinct:
sm5713_i2c_read_byte() returns a byte value on success or a negative errno
after its retry loop; sm5713_i2c_write_byte() returns a non-negative write
result or a negative errno. Callers must preserve the signed int result
until checking it.

sm5713_i2c_guaranteed_wbyte() is not a reliable verified-write contract.
It loops while the readback differs from the requested byte, but a negative
readback is treated only as a mismatch. When its retry limit is reached it
returns the most recent write result, which can be non-negative even though
the readback was never verified. A later repair must distinguish write
completion from readback verification without changing register policy.

The separate Type-C PHY helpers in drivers/usb/typec/sm5713/sm5713_typec.c
have these contracts:

- sm5713_usbpd_read_reg(): 0 and valid dest on success; negative errno on
  failure; destination is not valid on failure.
- sm5713_usbpd_write_reg(): non-negative SMBus result on success; negative
  errno on failure.
- sm5713_usbpd_multi_write(): returns 0 on non-negative block-write
  completion, negative errno on failure.
- sm5713_usbpd_multi_read(): returns a negative errno on SMBus failure,
  but currently returns 0 for any non-negative byte count. Unlike
  sm5713_bulk_read(), it does not require ret == count. A short block
  read can therefore be reported as success with only part of the buffer
  populated. This is a confirmed helper-contract defect and a separate
  Run #48 repair candidate.

### Source inventory and caller classifications

The branch source inventory found the following helper-reference groups.
Counts are source-line matches and include helper definitions where noted;
they are navigation counts, not a count of unique runtime transactions.

- sm5713-muic.c: 84 byte/core-helper references.
- sm5713-muic-afc.c: 40 MUIC byte-helper references.
- sm5713_charger.c: 50 charger helper references.
- sm5713_charger_oper.c: 22 charger helper references.
- sm5713_fuelgauge.c: exactly 106 sm5713_read_word() and 105
  sm5713_write_word() call references.
- sm5713-irq.c: 10 shared I2C helper references.
- sm5713_typec.c: 63 read-helper, 89 write-helper, 5 multi-read-helper,
  and 4 multi-write-helper references, including the four helper definitions.
- leds-sm5713-rgb.c: 7 shared helper references.
- leds-sm5713-fled.c: 5 shared helper references.

#### MUIC byte access

Confirmed error-consumption paths:

- sm5713_get_vbus_value() reads INTMASK2, INT2, VBUS voltage bytes and
  later performs voltage arithmetic without validating every read. The
  existing retry timeout returns 0; preserve that behavior only where it
  is an intentional documented fallback, not as a substitute for checking
  negative errno.
- set_manual_sw() logs a failed CFG1 read but continues bit operations and
  may write a derived value.
- sm5713_set_afc_ctrl_reg() in sm5713-muic-afc.c logs a failed AFCCNTL
  read but continues bit manipulation and may write a derived value.
- sm5713_muic_BCD_rescan() derives and writes REVID2 bits from an unchecked
  read.
- sm5713_muic_bc12_retry_check() classifies the accessory using unchecked
  interrupt, charger-type and VBUS reads.
- sm5713_muic_get_jig_status() consumes DEVICETYPE2 without checking a
  negative result before testing JIG bits.
- sm5713_muic_if_check_usb_killer() performs INTMASK1 and USB-killer
  enable read-modify-write operations, then makes a detection decision from
  unchecked INT1/DEVICETYPE2 reads. Its cleanup writes also need independent
  error reporting.
- sm5713_muic_detect_dev() uses unchecked DEVICETYPE1/2, CNTL, MANUAL_SW,
  AFCCNTL and VBUS reads to determine accessory state.
- sm5713_muic_reg_init() performs multiple unchecked reads, derives
  AFC_CNTL2 and CNTL writes from them, ignores write results, and returns
  its initially zero ret. Probe therefore cannot learn that the register
  initialization sequence failed.
- sm5713_muic_debug_reg_log() stores signed read results in u8 diagnostic
  slots; failures are rendered as truncated values rather than unavailable
  registers.
- sm5713_read_reg_dump() reuses one u8 value across reads and ignores
  each return code, so a failed read can print the preceding register's
  value as if it belonged to the failed register.

Passing or distinct cases:

- sm5713_init_rev_info() checks the DeviceID read before updating vendor
  and version fields.
- sm5713_muic_get_adc() returns the signed helper result to its caller;
  its callers must retain and check that result.
- sm5713_muic_show_mansw() checks for a negative read before formatting.
- set_com_sw() reads MANUAL_SW for logging but writes a fixed requested
  switch value rather than a value derived from the read. Its read is not a
  read-modify-write prerequisite; the write result is checked and logged.
- The old set_ctrl_reg() and sm5713_dcd_rescan() implementations are inside
  #if 0 blocks and are not active call paths. They must not be counted as
  live defects or used as evidence of runtime behavior.

#### AFC/QC20 state machine

The following active paths contain unchecked reads or unchecked dependent
operations:

- muic_disable_afc() consumes AFCTXD without checking the read result.
- muic_get_vbus_value() does not check INTMASK2, INT2, VBUS_VOLTAGE1 or
  VBUS_VOLTAGE2 reads before bit tests and voltage arithmetic.
- muic_afc_prepare_work() uses an unchecked AFCCNTL read for QC20 field
  construction. Its AFC branch also uses unchecked INTMASK2, INT2,
  AFCSTATUS and AFCTXD reads during negotiation and voltage classification.
- sm5713_afc_ta_attach() logs negative REVID1/AFCSTATUS reads but continues
  VBUS and AFC state decisions.
- sm5713_afc_ta_accept() uses an unchecked DEVICETYPE1 read to select the
  next VBUS-read path.
- sm5713_afc_vbus_update() performs VBUS voltage arithmetic and AFC/QC20
  classification using unchecked VBUS1/VBUS2/DEVICETYPE1 reads; later
  AFCCNTL/AFCTXD reads in the same state flow also need explicit checks.
- sm5713_afc_multi_byte() logs failed AFC_RXD reads but can still select
  one of the failed values and write it to AFCTXD.
- sm5713_afc_error() reads AFCSTATUS, DEVICETYPE1 and AFCCNTL without
  consistently stopping before retry, QC20 field update or accessory-state
  changes.
- hv_muic_change_afc_voltage() compares a requested value against an
  unchecked AFCTXD read.
- muic_afc_retry_work() uses unchecked AFCSTATUS and VBUS-valid reads to
  decide whether to detach or trigger DP reset.
- sm5713_hv_muic_init_detect() uses AFCTASTATUS without checking the read
  before starting AFC attach handling.

The AFC/QC20 state sequence is now mapped at source level: charger readiness
and TA attach, prepare-current wait, AFC or QC20 voltage request, accept/error
handling, VBUS measurement/update, retry and fallback states, torch/flash
voltage transitions, and CCIC abnormal-state retry. These paths need
error-specific transitions; a negative errno must not be mistaken for an
interrupt bit, register field, voltage or accessory type. Do not change the
existing requested voltages, current limits, retry policy, or state ordering
in the semantic-audit milestone.

#### AFC/MUIC asynchronous lifetime finding

sm5713_hv_muic_initialize() initializes the global AFC init work and the
per-device delayed works afc_retry_work, afc_torch_work,
afc_prepare_work, and (when enabled) ccic_afc_work. The MUIC probe also
initializes bc12_retry_work when that configuration is enabled.

sm5713_muic_remove() currently synchronously cancels debug_work, frees
MUIC IRQs, destroys mutexes and frees muic_data, but does not synchronously
cancel the AFC delayed works, global AFC init work, or BC1.2 retry work. The
AFC work callbacks dereference afc_init_data/muic_data. The global
afc_init_data pointer is also not cleared by the remove path. This is a
confirmed source-level teardown/use-after-free risk if any of those works
are pending or running during removal. It requires a dedicated lifecycle
repair with a complete schedule/cancel audit and teardown-order regression
guard; it is not repaired here.

#### Charger and charger-oper

Passing checked paths:

- psy_chg_get_online(), psy_chg_get_status(), psy_chg_get_health(),
  psy_chg_get_charge_type(), psy_chg_get_present(), and the four chg_get_*()
  current/voltage getters check each prerequisite byte read and return its
  negative errno.
- aicl_work() checks its initial and loop status reads and checks the
  current-reduction helper before using its result.
- sm5713_charger_enable_aicl_irq() checks the INTMSK2 diagnostic read.

Confirmed unchecked paths:

- chg_set_input_current_limit() tests FACTORY1 bits after an unchecked
  read. A failed read can select the wrong branch before VBUSCNTL update.
- chg_print_regmap() ignores sm5713_bulk_read() status and prints a
  zero-initialized or partially unavailable register map as if complete.
- psy_chg_set_charging_enable() consumes STATUS2 without checking it
  before watchdog-expiry handling.
- sm5713_chg_set_property()'s CHARGE_CONTROL_LIMIT_MAX path consumes
  STATUS2 without checking it before queuing AICL work.
- chg_vbusuvlo_isr() uses FACTORY1 without checking the read before
  bypass-mode detection.
- chg_otgfail_isr() uses STATUS3 without checking the read before OTG
  overcurrent notification and OTG disable.
- sm5713_charger_shutdown() consumes FACTORY1 without checking it before
  deciding whether to disable bypass mode.
- Multiple void charger setters ignore sm5713_update_reg() failures.
  The register helper itself is fail-safe, but callers cannot report or
  coordinate a partially completed multi-register configuration.

sm5713_charger_oper_get_vbus_voltage() uses unchecked STATUS1 and
CHGCNTL10 reads around the VBUS measurement trigger; the latter enters
voltage arithmetic. sm5713_charger_oper_en_factory_mode() uses unchecked
STATUS3 before recording nENQ4 state and runs a multi-register write sequence
without checking individual sm5713_update_reg() results. These are
error-propagation concerns only; no factory-mode or charging policy is
changed by this report.

#### Fuel gauge

The inventory confirms 106 word-read and 105 word-write call references.
They are not 106 equivalent defects. The caller classes are:

Passing or partly protected paths:

- sm5713_fg_periodic_read() checks each word read and aborts its diagnostic
  collection on failure.
- sm5713_fg_calculate_iocv() checks the history-status read, validates
  history count before indexing, and checks each LB/CB voltage/current read
  before using it. Preserve the existing Run #43 IOCV bounds guard.
- sm5713_get_device_id() checks the negative result before storing the ID.
- sm5713_fg_alert_init() checks STATUS and CNTL reads and checks its
  dependent writes.
- sm5713_get_ocv(), sm5713_get_curr(), sm5713_get_temperature() and
  sm5713_get_cycle() have explicit fallback values after failed reads.
  Those fallbacks are existing behavior, not proof that all upstream
  measurement paths are safe.
- sm5713_fg_set_vempty() checks threshold writes; its subsequent reads are
  diagnostic readback only and should be marked unavailable on error.

Confirmed unchecked or incomplete paths:

- sm5713_fg_check_reg_init_need() masks OP_STATUS without checking for a
  negative word-read result. An I2C failure can be interpreted as an
  initialization decision.
- sm5713_voffset_cancel() uses AUX_STAT and VOLT_CAL results without
  checking them before calibration-related calculations and writes. Because
  it is void, its future recovery contract must be designed explicitly.
- sm5713_get_vbat() uses AUX_STAT and BAT_PTT1 results without checking
  them before mode decisions and possible writes. Its final VBAT fallback
  does not protect these earlier control decisions.
- sm5713_get_asoc() consumes AGING_CTRL, AGING_INFO, USER_RESERV_2 and
  SOC_CYCLE without individual error checks before SOH calculations and
  possible writes.
- sm5713_adabt_full_offset() consumes DP_CSP_I_OFF, AUX_STAT and CURRENT
  results without validating them before offset calculations and writes.
- sm5713_get_full_chg_mq(), sm5713_meas_eq_dump(),
  sm5713_meas_mq_suspend(), sm5713_meas_mq_resume(),
  sm5713_meas_mq_start() and sm5713_meas_mq_dump() need distinct
  error handling for measurement data versus measurement-state control.
  In particular, failed AUX/Q_MEAS/Q_EST reads must not be treated as valid
  MQ state or copied into dependent writes.
- sm5713_abnormal_reset_check() masks RESET before checking for a negative
  result and uses the initialization predicate to select reset handling.
  Its CNTL read is also unchecked.
- sm5713_fg_reg_init() ignores many configuration/table write results.
  It checks selected later reads and the IOCV path, but it can still continue
  after earlier essential configuration writes fail. Its final USER_RESERV_1
  read is unchecked before version/error bits are written.
- sm5713_fg_init() consumes USER_RESERV_1 without checking it before
  evaluating the I2C_ERROR_REMAIN bit. The optional long-life Q_MAX read is
  also unchecked. Initialization must not be declared complete if required
  configuration or state cannot be established.
- sm5713_fg_set_jig_mode_real_vbat() uses the AUX_STAT read without
  checking it before changing real-VBAT mode.
- sm5713_fg_reset_capacity_by_jig_connection() performs a word
  read-modify-write on USER_RESERV_1 without checking the read.
- sm5713_asoc_init() uses AGING_CTRL and USER_RESERV_2 reads without
  checking them before state updates and possible writes.
- sm5713_update_all_value() has an inline diagnostic OCV_STATE read and
  two MISC read-modify-write paths that need error checks before writing.
- sm5713_fg_test_read(), sm5713_fg_buffer_read() and
  sm5713_fuelgauge_debugfs_show() are diagnostic paths. They currently
  display failed reads as values; the debugfs path also stores the 16-bit
  read result in a u8, truncating valid high bits and negative errors.
- sm5713_get_soc() has an explicit 500 fallback for a failed SOC read,
  but subsequently tests bit 15 of the negative ret value and can
  overwrite the fallback with zero. The failure path must be separated from
  valid SOC sign/status-bit interpretation.
- Fuel-gauge shutdown and several setup/measurement helpers ignore write
  errors. These writes must be classified by whether they are essential
  configuration, best-effort diagnostics, or state transitions before a
  repair is designed.

#### MFD IRQ and shared interrupt handling

sm5713_irq_thread() checks the byte INT_SOURCE read and checks charger and
MUIC bulk-read returns before dispatching nested IRQs. The core bulk helper
also rejects short reads. One diagnostic log currently prints irq_src
before checking the read return, so the log can consume an uninitialized
byte on failure.

The fuel-gauge interrupt branch is not equivalently protected: it ignores
both mask-write results and masks the direct sm5713_read_word() result into
the IRQ byte without checking for a negative errno. It can dispatch a false
FG interrupt bitmap after an I2C failure. sm5713_irq_init() and
sm5713_irq_sync_unlock() also ignore mask-register write errors; their
void IRQ-chip callback shape requires logging/recording policy rather than
blind error returns.

#### Type-C / USB-PD PHY

The Type-C PHY helper layer has an independent error surface from the MFD
helpers. In addition to the short-read defect in sm5713_usbpd_multi_read(),
many callers ignore read or write status:

- sm5713_set_dfp(), sm5713_set_ufp(), sm5713_set_src(),
  sm5713_set_snk(), sm5713_set_detach(), and
  sm5713_set_vconn_source() use unchecked read-modify-write inputs.
- sm5713_adc_value_read() does not stop or mark its output invalid when
  ADC_CTRL2 reads fail; sm5713_corr_sbu_volt_read() and
  sm5713_vbus_adc_read() do not consistently propagate prerequisite
  read/write failures.
- sm5713_check_cc_state(), sm5713_notify_rp_current_level() and
  sm5713_notify_rp_abnormal() use CC/PD status reads without checking
  negative results before role/current notifications.
- sm5713_usbpd_set_rp_scr_sel(), sm5713_protocol_layer_reset(),
  sm5713_cc_state_hold_on_off(), sm5713_get_rx_buf_st(),
  sm5713_src_transition_to_default(), and other role/state helpers
  ignore read/write failures while changing CC/PD control state.
- sm5713_poll_status() performs INT and STATUS multi-reads, overwrites
  the first return value with the second, and does not reject either
  failure before processing the buffers and generating state/IRQ events.
- sm5713_receive_message() logs a failed header read but still consumes
  the header; its RX_SRC read is also unchecked before setting message
  origin. The object read path must stop before copying data on any
  failed/short block read.
- sm5713_usbpd_notify_attach() logs a failed CC_STATUS read but continues
  into attach/role classification. sm5713_usbpd_check_rid() and
  water-detection paths similarly consume unchecked status bytes.
- sm5713_usbpd_reg_init() and several recovery/role paths issue sequences
  of writes without checking each operation; a partial sequence must not
  be represented as a successful mode transition.
- sm5713_usbpd_debug_reg_log() is diagnostic and must distinguish
  unavailable registers from valid values.

sm5713_write_msg_header(), sm5713_write_msg_obj(),
sm5713_send_msg(), sm5713_read_msg_header() and
sm5713_read_msg_obj() do return transport errors to their callers. Their
effective reliability still depends on fixing the multi_read() exact-length
contract and ensuring the caller does not consume buffers after a failed
header or object read.

#### FLED and RGB LED callers

leds-sm5713-fled.c uses sm5713_update_reg() for mode and current fields
but ignores the returned status in its void setters. leds-sm5713-rgb.c
ignores update/write results in mode, enable, reset, brightness and dimming
operations. color_led_print_reg() ignores bulk-read status and can print
unavailable register values. These are lower-priority accessory-output
error-propagation paths, but they belong in the same complete helper audit.

### Approved Run #48 repair specification

The following is a repair specification, not authorization to edit source in
Run #47. Repairs must be narrow, caller-specific, and preserve the existing
hardware policy and successful-path register sequence.

1. Read contract enforcement: retain signed results; check every read before
   using its destination, bit mask, arithmetic, state decision or dependent
   write. For word reads, use < 0; zero is valid data.
2. Read-modify-write: do not write a derived register value after a failed
   prerequisite read. Fixed-value writes that do not depend on a read must
   be classified separately.
3. Measurement fallback: preserve only explicitly documented existing
   fallback behavior. Do not convert arbitrary I2C errors to 0, 4000 mV,
   500 SOC, or a guessed voltage/current. Do not update averaged or cached
   measurements from invalid data.
4. Initialization: classify essential versus optional register writes.
   Essential setup failure must stop initialization and prevent the
   initialized flag from being asserted. Do not invent rollback sequences
   for registers whose prior values are not known.
5. IRQ handling: abort dispatch when the status source required for that
   dispatch is invalid. Always release any temporary interrupt mask/lock
   through a cleanup path; do not synthesize status bits from errno.
6. Diagnostics: emit an explicit unavailable/error marker and preserve the
   errno. Never reuse a prior register value or truncate a negative result
   into an unsigned diagnostic byte.
7. Multi-register sequences: define the partial-completion contract.
   Propagate the first failure, record which writes may already have landed,
   and use rollback only where the prior state is known and rollback itself
   is safe.
8. Type-C block reads: require the exact requested byte count in
   sm5713_usbpd_multi_read() and return -EIO for a short read, matching the
   core bulk-read contract.
9. AFC/MUIC lifecycle: synchronously cancel all AFC init/delayed work and
   optional BC1.2 retry work before destroying locks/freeing muic_data;
   clear the global AFC data pointer only after workers are quiesced. Audit
   every schedule site and probe-failure/remove/shutdown ordering first.
10. Write-result propagation: convert or wrap void setters only where
    their call graph can handle an error. Preserve required cleanup actions
    even when an earlier write fails; do not let one failure skip mandatory
    resource release.

### Run #48 regression and validation matrix

- Helper contract tests: byte read destination unchanged on failure; word
  read negative errno distinct from valid zero; write helpers preserve
  their documented success result; core and Type-C block reads reject
  short transfers.
- MUIC/AFC/QC20: inject failures at CFG1, AFCCNTL, INTMASK2, INT1/2,
  DEVICETYPE1/2, AFCSTATUS, AFCTXD, VBUS1/2 and AFCTASTATUS. Assert no
  derived write, voltage arithmetic, false accessory classification or
  invalid AFC/QC20 transition follows.
- Charger: inject FACTORY1, STATUS1/2/3, INTMSK2 and CHGCNTL10 failures.
  Assert no false bypass/OTG/AICL action and preserve the already-checked
  power-supply getter behavior.
- Fuel gauge: inject OP_STATUS, AUX_STAT, VOLT_CAL, BAT_PTT1,
  USER_RESERV_1/2, aging, Q_MEAS/Q_EST/Q_DUMP, SOC and IOCV history
  failures. Assert no invalid calibration, capacity, reset, initialization
  or MQ state write; preserve IOCV bounds and explicit fallback semantics.
- MFD IRQ: inject INT_SOURCE, charger/MUIC block, FG status and mask-write
  failures. Assert no nested IRQ dispatch from invalid source data.
- Type-C/PD: inject CC_STATUS, STATUS, PD state, ADC, RX header/object,
  INT and STATUS block failures. Assert no attach/role/VCONN/PD-message
  state transition follows invalid data.
- LED/FLED: inject update/write and diagnostic bulk-read failures; verify
  errors are not silently represented as successful output changes.
- AFC lifecycle: queue each delayed work item, begin remove, and verify
  synchronous cancellation completes before mutex destruction/free; verify
  no callback can dereference cleared/freed global or per-device data.
- After each approved Run #48 repair group: add a narrowly scoped static
  regression guard, run the Android 12 permissive One UI Actions build,
  inspect full logs and artifact checksums. Build success is not physical
  hardware validation.

### Run #47 acceptance record

- [x] Confirm repository, audit branch and exact Run #46 starting HEAD.
- [x] Confirm Run #46 Actions success and parent relationship to Run #45.
- [x] Verify shared byte/word/bulk/update helper contracts.
- [x] Inventory MUIC, AFC/QC20, charger, charger-oper, fuel-gauge, MFD IRQ,
  Type-C/PD, FLED and RGB helper callers.
- [x] Classify existing checked paths separately from unchecked paths.
- [x] Map AFC/QC20 state transitions and identify the missing MUIC work
  cancellation/global-pointer teardown.
- [x] Define caller-specific recovery rules and regression tests.
- [x] Record a separate Run #48 repair specification without source edits.
- [ ] Run #47 documentation commit and its push-triggered GitHub Actions
  verification.
- [ ] Physical Galaxy A50 fault-injection, charging, accessory and battery
  runtime validation remain outstanding.
- [ ] Android 17 / One UI 9 compatibility remains unverified.

Only this audit log is changed by Run #47. No SM5713 source, charging policy,
AFC/QC20 voltage/current setting, fuel-gauge calibration, DTB/DTBO, installer,
or SELinux default is changed. No default branch, pull request, force push,
device flash, or physical hardware modification is performed.
