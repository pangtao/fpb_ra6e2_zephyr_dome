.. zephyr:code-sample:: flash_config_test
   :name: Flash Configuration Storage Test
   :relevant-api: settings shell

Test configuration parameter storage in data flash using Settings API.

Overview
********

This demo stores configuration parameters in the RA6E2 **data flash** (4 KB)
using Zephyr's Settings subsystem with NVS backend. It provides a shell-based
interactive interface for testing parameter persistence on the FPB_RA6E2 board.

.. important::

   **Why data flash, not code flash?**

   RA6E2 code flash has ``write_block_size = 128`` bytes, which exceeds the
   NVS internal limit of ``NVS_BLOCK_SIZE = 32`` bytes. When ``nvs_mount()``
   detects ``write_block_size > NVS_BLOCK_SIZE``, it returns ``-EINVAL`` and
   the settings backend silently fails — ``settings_save_one()`` returns
   ``-ENOENT`` (-2) because ``settings_save_dst`` is never registered.

   The data flash has ``write_block_size = 4`` bytes, well within the NVS
   limit. Therefore, NVS must use data flash (``flash1``), not code flash.

Features
========

- Multiple parameter types: integer, string, boolean
- Automatic boot counter increment (uint32_t, overflow-safe)
- Persistent storage across power cycles
- Interactive shell commands for testing
- Built-in automated test suite
- NVS wear leveling across 2 x 2 KB sectors (data flash)
- Diagnostic command for troubleshooting

Configuration Parameters
========================

- ``boot_count``: Boot counter, auto-incremented (uint32_t)
- ``device_id``: Device identifier (uint32_t)
- ``device_name``: Device name string (max 31 chars + null)
- ``calibration``: Calibration value (int32_t)
- ``mode``: Operation mode (0-255)
- ``sample_rate``: Sampling rate in Hz
- ``feature_enabled``: Feature enable flag (true/false)

Requirements
************

- FPB_RA6E2 board
- J-Link debugger
- Serial terminal (115200 baud)

Building and Running
********************

.. important::

   The board overlay file must be explicitly passed via ``-DDTC_OVERLAY_FILE``.
   Zephyr does not auto-detect the overlay for this board.

Build and flash the sample:

.. code-block:: console

   cd /home/pt/renesas_workspace
   west build -p auto -b fpb_ra6e2 app/12_flash_test \
     -- -DDTC_OVERLAY_FILE=app/12_flash_test/boards/r7fa6e2bb.overlay
   west flash

Connect to the serial console and use shell commands.

Shell Commands
**************

Built-in Settings Commands
===========================

Note: Zephyr 4.x Settings shell uses ``read``/``write``/``delete``/``list``.

List all configuration items::

   uart:~$ settings list

Read a specific parameter::

   uart:~$ settings read config/device_name

Write a parameter::

   uart:~$ settings write config/device_name MyDevice

Delete a parameter::

   uart:~$ settings delete config/calibration

Application Commands
====================

Show current configuration::

   uart:~$ config show

Set a parameter (auto-saves to flash)::

   uart:~$ config set device_name MyBoard
   uart:~$ config set calibration 2000
   uart:~$ config set feature_enabled true

Save all configuration::

   uart:~$ config save

Reset to defaults::

   uart:~$ config reset

Run automated tests::

   uart:~$ config test

Show flash/NVS diagnostics::

   uart:~$ config diag

Testing
*******

Power Cycle Test
================

1. Flash the demo and observe boot_count = 1
2. Power cycle the board (or ``west flash`` to re-flash same firmware)
3. Observe boot_count = 2 (data persists in data flash)
4. Modify configuration with ``config set``
5. Power cycle and verify persistence

Automated Test
==============

Run ``config test`` to execute:

- Integer write/read test
- String write/read test
- Parameter deletion test (calibration is restored afterward)
- Settings load test
- Boot counter persistence test

Expected output::

   ========================================
   Running Automated Tests...
   ========================================

   Test 1: Write/Read Integer (device_id)...
     PASS: Integer saved

   Test 2: Write/Read String (device_name)...
     PASS: String saved

   Test 3: Delete Parameter (calibration)...
     PASS: Parameter deleted

   Test 4: Settings List...
     PASS: Subtree loaded

   Test 5: Boot Counter Persistence...
     PASS: Boot count incremented to 2

   ========================================
   Test Results: 5/5 passed
   ========================================

Flash Layout
************

RA6E2 has two flash regions:

+------------------+----------+----------------+--------------------+
| Region           | Size     | write_block    | erase_block        |
+==================+==========+================+====================+
| Code flash (f0)  | 256 KB   | 128 bytes      | 8 KB (region 0)    |
|                  |          |                | 32 KB (region 1)   |
+------------------+----------+----------------+--------------------+
| Data flash (f1)  | 4 KB     | 4 bytes        | 64 bytes           |
+------------------+----------+----------------+--------------------+

This demo uses the **data flash** (``flash1``) for NVS storage:

- Storage partition: full 4 KB data flash
- NVS sector size: 32 x 64 = 2048 bytes (2 KB)
- NVS sector count: 2 (1 active + 1 for GC)
- Total NVS usable: 2 KB per sector, ~56 bytes per config entry
- Effective capacity: ~30 entries per sector (one sector reserved for GC)

Key Configuration
=================

- ``CONFIG_SETTINGS_NVS_SECTOR_SIZE_MULT=32`` — each NVS sector = 32 erase
  blocks = 32 x 64 = 2048 bytes
- ``CONFIG_SETTINGS_NVS_SECTOR_COUNT=2`` — minimum for wear leveling
- ``CONFIG_MPU_ALLOW_FLASH_WRITE=y`` — allow MPU write access to flash
- ``CONFIG_NVS_INIT_BAD_MEMORY_REGION=y`` — auto-format fresh/corrupt flash

Debugging Journey
*****************

This section documents the issues encountered during development and their
solutions, as a reference for similar projects.

Problem 1: Overlay Not Applied
===============================

**Symptom**: ``settings_save_one()`` returns ``-ENOENT`` (-2).

**Cause**: The overlay file ``boards/r7fa6e2bb.overlay`` was not auto-detected
by Zephyr's build system. ``DTC_OVERLAY_FILE`` was empty in CMakeCache.txt.

**Fix**: Pass the overlay explicitly via CMake::

   west build -- -DDTC_OVERLAY_FILE=app/12_flash_test/boards/r7fa6e2bb.overlay

**Lesson**: Zephyr 4.3 board overlay auto-detection depends on
``BOARD_QUALIFIERS`` string matching. For ``fpb_ra6e2``, the expected
overlay filename may not match ``r7fa6e2bb.overlay``. Always verify
``DTC_OVERLAY_FILE`` in the build output.

Problem 2: NVS Mount Returns -EINVAL (Root Cause)
===================================================

**Symptom**: Even with overlay correctly applied (verified via ``zephyr.dts``),
``settings_subsys_init()`` returns ``-22`` (``-EINVAL``). The global pointer
``settings_save_dst`` remains ``NULL``, causing all ``settings_save_one()``
calls to return ``-ENOENT``.

**Debugging Steps**:

1. Added ``config diag`` shell command to call ``flash_area_open()`` and
   ``settings_subsys_init()`` separately, printing return codes.
2. ``flash_area_open()`` succeeded with correct partition info.
3. ``settings_subsys_init()`` returned ``-22`` (``-EINVAL``).
4. Read the NVS source code at ``subsys/fs/nvs/nvs.c`` function
   ``nvs_mount()`` (line ~1023)::

      if (write_block_size > NVS_BLOCK_SIZE || write_block_size == 0) {
          LOG_ERR("Unsupported write block size");
          return -EINVAL;
      }

5. RA6E2 code flash ``write_block_size = 128`` (from device tree), but
   ``NVS_BLOCK_SIZE = 32`` (hard-coded in ``nvs_priv.h``). Since
   ``128 > 32``, NVS rejects the code flash device.

**Root Cause**: NVS requires ``flash_device.write_block_size <= 32``. RA6E2
code flash has ``write_block_size = 128``, making it **incompatible with NVS**.

**Fix**: Switch NVS storage from code flash (``flash0``) to data flash
(``flash1``), which has ``write_block_size = 4``.

**Lesson**: Always check ``write_block_size`` when selecting a flash region
for NVS. Code flash on Renesas RA MCUs typically has large write blocks
(128+ bytes) that exceed NVS limits. Data flash is designed for frequent
small writes and is the correct choice.

Problem 3: Label Conflict When Moving Partition
================================================

**Symptom**: Device tree compilation error — ``Label 'storage_partition'
appears on flash@0/.../partition@0 and flash@8000000/.../partition@0``.

**Cause**: The board DTS defines ``storage_partition`` in ``flash0``. The
overlay adds a new ``storage_partition`` in ``flash1`` without removing the
original.

**Fix**: Use ``/delete-node/ &storage_partition;`` at the top of the overlay
to remove the original before defining the new one in ``flash1``.

Problem 4: Startup Log Not Visible on Serial
=============================================

**Symptom**: After ``west flash``, no boot messages appear on the serial
port. Only shell prompts are visible after pressing Enter.

**Cause**: The MCU boots and prints all ``printk()`` messages within
milliseconds. By the time the serial port is opened, the output has already
been sent. The UART buffer does not retain unsent data.

**Workaround**: Use RTT via J-Link debugger, or check ``config show``
after connecting to verify the boot state.

Diagnostic Command
==================

The ``config diag`` command provides runtime diagnostics::

   uart:~$ config diag
   flash_area_open: rc=0
     fa_off=0x0 fa_size=0x1000
     flash_area_sectors: rc=0 cnt=64
       [0] fs_off=0x0 fs_size=0x40
       [1] fs_off=0x40 fs_size=0x40
       ...
   settings_subsys_init: rc=0

If ``settings_subsys_init`` returns non-zero, check:

- Return code ``-22`` (EINVAL): ``write_block_size`` too large for NVS
- Return code ``-12`` (ENOMEM): partition too small
- Return code ``-6`` (ENXIO): flash device not found

Troubleshooting
***************

Settings initialization fails (rc=-22 / -2)
=============================================

- Verify ``write_block_size`` of the target flash: code flash (128) **cannot**
  be used with NVS. Use data flash (4) instead.
- Ensure the overlay targets ``&flash1`` (data flash), not ``&flash0``.
- Check ``CONFIG_MPU_ALLOW_FLASH_WRITE=y`` is enabled.

Configuration not saved
=======================

- Run ``config diag`` to check ``settings_subsys_init`` return code.
- Use ``config save`` or verify ``settings_save_one()`` return value.
- Check that ``CONFIG_NVS_INIT_BAD_MEMORY_REGION=y`` is set for fresh flash.

Shell not responding
====================

- Check serial terminal settings (115200 8N1)
- Verify ``CONFIG_SHELL_BACKEND_SERIAL=y``
- If log output is garbled with shell prompt, set ``CONFIG_SHELL_LOG_BACKEND=n``
- After J-Link debug session halt, the MCU may need a clean reset

Overlay not taking effect
=========================

- Verify ``Found devicetree overlay: ...`` in build output
- Check ``DTC_OVERLAY_FILE`` in ``build/CMakeCache.txt``
- Always pass overlay explicitly::

   west build -- -DDTC_OVERLAY_FILE=<path/to/overlay>

Sample Output
*************

.. code-block:: console

   uart:~$ config show

   ========================================
   Current Configuration:
   ========================================
   Boot Count:       3
   Device ID:        0x12345678
   Device Name:      FPB_RA6E2_Demo
   Calibration:      1000
   Mode:             1
   Sample Rate:      1000 Hz
   Feature Enabled:  true
   ========================================

   uart:~$ config set calibration 5000
   OK: calibration set to 5000
   Configuration saved to flash

   uart:~$ config set feature_enabled false
   OK: feature_enabled set to false
   Configuration saved to flash

   uart:~$ config test

   ========================================
   Running Automated Tests...
   ========================================

   Test 1: Write/Read Integer (device_id)...
     PASS: Integer saved

   Test 2: Write/Read String (device_name)...
     PASS: String saved

   Test 3: Delete Parameter (calibration)...
     PASS: Parameter deleted

   Test 4: Settings List...
     PASS: Subtree loaded

   Test 5: Boot Counter Persistence...
     PASS: Boot count incremented to 4

   ========================================
   Test Results: 5/5 passed
   ========================================

   uart:~$ config reset
   Configuration reset to default values

File Structure
*************

.. code-block:: console

   app/12_flash_test/
   ├── src/
   │   └── main.c                    # Main program with shell commands
   ├── boards/
   │   └── r7fa6e2bb.overlay        # Data flash partition overlay
   ├── CMakeLists.txt                # Build configuration
   ├── prj.conf                      # Kconfig project settings
   ├── README.rst                    # This file
   └── sample.yaml                   # Twister test configuration

References
**********

- :ref:`settings_api`
- :ref:`shell_api`
- :ref:`nvs_api`
- :zephyr:code-sample:`settings`
- :zephyr:code-sample:`nvs`
- RA6E2 Group User's Manual: Hardware (flash memory characteristics)
