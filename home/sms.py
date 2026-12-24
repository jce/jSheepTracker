#!/usr/bin/env python3
import sys, subprocess
import secret

# The remote machine is a Pinephone with Nura (formerly postmarketOS). SSH enabled, key installed.

def remote(command):
    rv = subprocess.run(["ssh", "-o", "BatchMode=yes", "user@" + secret.modem_ip, command], capture_output=True, text=True, timeout=30)
    if rv.returncode != 0:
        raise RuntimeError(f"remote '{command}' failed: {rv.stderr.strip()}")
    return rv.stdout

def send_sms(text, nr):
    rv0 = remote("mmcli -L")        
    m = rv0.split("/Modem/", 1)[1].split(' ')[0]        # Figure out the modem index. As it jumps around sometimes.
    rv1 = remote(f"mmcli -m {m} --messaging-create-sms=\"text='{text}',number='{nr}'\"")
    s = rv1.split("/SMS/", 1)[1].split(' ')[0].strip()  # Same for the sms index. It changes from sms to sms.
    rv2 = remote(f"mmcli -s {s} --send")
    rv3 = remote(f"mmcli -m {m} --messaging-delete-sms={s}")
    return rv2.strip()

def main():
    for nr in secret.numbers:
        rv = send_sms(sys.argv[1], nr)
        print(rv)        

if __name__ == "__main__":
    main()
