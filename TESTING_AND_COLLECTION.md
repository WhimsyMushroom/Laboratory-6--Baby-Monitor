# Baby Monitor testing and collection

## Native unit tests

In VS Code, open **Terminal → Run Task → Baby Monitor: Native unit tests**.
On Windows, you can also run `.\run-native-tests.cmd` from `ESP32_Firmware`.
The script uses temporary build directories to avoid write permissions on `.pio`.
For other systems, run `pio test -e native` with a host C++ compiler on PATH.
The tests cover the crying score rule and upload buffer and cooldown rules. They run on the computer without an ESP32.

## Statistical test

In VS Code, use **Terminal → Run Task → Baby Monitor: Statistical test**.
From the project root, you can also run `python testing/statistical_test.py`.
The script uses the counts in `testing/edge_matrix.json` and prints accuracy,
class precision, recall, F1, Wilson confidence intervals, and a one-sided
binomial test. The current report is in `testing/statistical_report.txt`.

To analyze another run, copy the JSON file, update its source and counts, then
run `python testing/statistical_test.py --matrix path/to/matrix.json`.
Rows are actual crying and noise. Columns are predicted crying, noise, and
uncertain. Uncertain outcomes count as errors. Add `--output report.txt` to
save the report. The script does not fetch fresh predictions from Studio.

The supplied matrix was transcribed from the Studio float32 model-testing
display. Related windows may not be independent, so the intervals and
binomial p-value are exploratory. Evaluate independent recordings from the
target microphone to estimate real-world performance. The Studio model may
differ from the firmware on the board.

Run the report calculation checks with `python -m unittest discover -s testing -v`
from the project root.

## Firmware

The firmware uses the version 8 float32 export of Edge Impulse project 1192433 from `ei_model_v8`, with `crying` and `noise` labels and 16,000 samples at 16 kHz per inference. The microphone supplies raw PCM to the model. Live decisions use the highest-scoring label with a 0.005 score floor. Alerts require two crying decisions and clear after three non-crying decisions. These values need evaluation with representative recordings. The model does not distinguish adult crying from infant crying explicitly.

Automatic uploads send the one second PCM window under the existing live decision's `crying` or `noise` label. Each label has its own 3-second upload interval, so a noise upload does not block a crying upload. Uploads run in a separate task. Review predicted labels before training. The manual recorder retains 10 seconds for `save crying` and `save noise` commands.

## Wi-Fi setup

Open COM8 at 115200 baud and send `wifi-setup` followed by Enter. This resets the saved Wi-Fi settings and reboots the board. Scan the QR printed in the monitor using the ESP RainMaker phone app, then select your 2.4 GHz home network. The monitor also prints a fallback QR URL. Keep the QR and its URL private.

## Edge Impulse uploads

Copy `ESP32_Firmware/include/edge_impulse_secrets.h.example` to `ESP32_Firmware/include/edge_impulse_secrets.h`, enter the project API key, and rebuild. The local header is ignored by Git and excluded from the backup. Never share the key or a firmware binary containing it.

After Wi-Fi connects, play a known crying recording. Confirm the serial monitor reports an automatic sample queued and an accepted HTTP response. Check Studio Data acquisition for the new one second sample. Automatic labels are model predictions, so review them before training. Ordinary noise is not uploaded automatically. Manual `save crying` and `save noise` commands still upload the last 10 seconds after enough history has accumulated.

## Dataset limitations

The project contained 1,132 training and 186 test samples when inspected. All were 1,000 ms long. The labels were `crying` and `noise`. Filenames alone could not establish whether adult crying, rain, music, TV, or household sounds were present. Collect representative negatives, including adult crying, and evaluate on held-out recordings. The current model cannot establish infant versus adult crying without supporting data and evaluation.

## Hardware checks

Use COM8 at 115200 baud. Check microphone peak and average levels, prediction scores, and state changes. Test known baby cries and separate ordinary sounds. RainMaker notifications require a connected and correctly provisioned device. Verify notification delivery in the phone app and inspect new uploads in Studio.
