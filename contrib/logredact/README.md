# Amazfish log redact

This is a helper script to strip private data from log files so they canbe shared with developers for bug research and troubleshooting.

## What the script redacts
When using the example file the following info is stripped via regexes:
- MAC adresses
- coordinate pairs
- Tokens, passwords following those keywords: apptoken|access_token|refresh_token|token|password|secret|api_?key
- device and user id's following those keywords: device_?id|did|uid|user_?id|imei|serial

You can add your own strings at the bottom of the rules file.

Note: This script does assume certain formats. It is not failsafe, because different devices and manufacturers may use different patterns and keywords.
Check the output before sending it and if needed add manual keywords.

## What the scrip doesn't redact

Data and measurements are currently not redacted. So info like your steps may still reveal personal data.

## Instructions

- rename redact_rules_example.txt to redact_rules.txt or any other name you prefer.
- fill in your credentials or other strings you wish to see stripped out.
- get log file e.g. with `adb shell journalctl -b -r | grep "harbour-amazfishd" >> amazfish.log`
- run redaction e.g. with `python3 redact_log.py amazfish.log -r redact_rules.txt -o amazfish_redacted.log --strip-hex --report`
- double check log file for remaining strings