# -*- coding: utf-8 -*-
"""
验证 FreeRTOS 演示模式是否在运行。
自动从 Listings/Project.map 解析变量地址（避免每次改代码地址漂移导致读错），
通过 ST-Link/SWD 连续采样 Action_Mode，看它是否按演示序列自动跳变。

用法：
    python tools/verify_demo.py
"""
import os
import re
import sys
import time

from pyocd.core.helpers import ConnectHelper

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MAP = os.path.join(ROOT, "firmware", "Listings", "Project.map")

ACTION_NAME = {
    0: "放松趴下", 1: "蹲下", 2: "站立", 3: "趴下", 4: "前进", 5: "后退",
    6: "左转", 7: "右转", 8: "摇摆", 9: "摇尾转场", 10: "前跳", 11: "后跳",
    12: "站立2", 13: "打招呼", 14: "伸懒腰", 15: "拉伸",
}


def symbol_addr(map_path, name):
    """从 Keil map 文件里取某个全局变量的 RAM 地址。"""
    with open(map_path, encoding="utf-8", errors="replace") as f:
        text = f.read()
    m = re.search(r"^\s*" + re.escape(name) + r"\s+(0x[0-9A-Fa-f]+)\s+Data", text, re.M)
    if not m:
        raise RuntimeError("在 map 中找不到符号: " + name)
    return int(m.group(1), 16)


def main():
    seconds = int(sys.argv[1]) if len(sys.argv) > 1 else 30
    addr_am = symbol_addr(MAP, "Action_Mode")
    addr_fm = symbol_addr(MAP, "Face_Mode")
    addr_rx = symbol_addr(MAP, "RxData_Voice")
    print("地址解析: Action_Mode=0x%08X Face_Mode=0x%08X RxVoice=0x%08X" %
          (addr_am, addr_fm, addr_rx), flush=True)

    with ConnectHelper.session_with_chosen_probe(target_override="stm32f103rc") as s:
        t = s.target
        t.halt()
        t.reset_and_halt()
        t.resume()
        print("=== 演示模式实测 %d 秒 ===" % seconds, flush=True)
        t0 = time.time()
        last = None
        seen = []
        while time.time() - t0 < seconds:
            t.halt()
            am = t.read16(addr_am)
            fm = t.read16(addr_fm)
            rx = t.read16(addr_rx)
            t.resume()
            cur = (am, fm, rx)
            if cur != last:
                if am not in seen:
                    seen.append(am)
                print("[%5.1fs] Action=%2d(%-8s) Face=%d RXV=0x%02X" %
                      (time.time() - t0, am, ACTION_NAME.get(am, "?"), fm, rx), flush=True)
                last = cur
            time.sleep(0.12)
        print("=" * 60, flush=True)
        print("观测动作:", [f"{a}({ACTION_NAME.get(a, '?')})" for a in seen], flush=True)
        ok = len(seen) >= 3
        print(">>> %s" % ("成功：演示任务自动循环，桌宠在动" if ok else "动作变化不足，需排查"), flush=True)
        return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
