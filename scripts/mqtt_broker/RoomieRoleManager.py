"""@file RoomieRoleManager.py

@brief Role management system for ESP32 intercom devices during active calls.
This module implements a thread-safe role manager that coordinates sender/receiver
assignments between two ESP32 intercom devices using queue-based event processing
and configurable timing policies.

@par Role Management Rules:
- First come, first serve priority for initial sender role assignment
- Each device gets a dedicated talking time of 5 seconds without preemption
- After 5 seconds, the device may be interrupted by the other device
- If a device stops talking, it immediately loses its sender role
- Both devices default to receiver mode after role release

@par Threading Architecture:
The role manager uses a separate monitor thread for event processing to ensure
thread-safe operation within the AppDaemon/Home Assistant environment.

@par
COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
"""

import threading
import queue
import time
from queue import Empty
from enum import Enum

PROTECTED_SPEAKING_DURATION_S = 5


class EventType(Enum):
    REQUEST = "request"
    RELEASE = "release"


class RoomieRoleManager:

    # NOTE: Create RoomieRoleManager object when creating the DuringCallState object.
    def __init__(self, dev_a_ip, dev_b_ip, cb_notify_devs):
        self.device_a_ip = dev_a_ip
        self.device_b_ip = dev_b_ip
        self.cb_notify_devs = (
            cb_notify_devs  # Callback: cb_notify_devs(sender_ip, receiver_ip)
        )

        self.current_sender_ip = None
        self.event_queue = queue.Queue()
        self.monitor_thread = None
        self.running = False

    # NOTE: Start monitoring in on_enter() function of DuringCallState
    def start_monitor_loop(self):
        self.running = True
        self.monitor_thread = threading.Thread(target=self._monitor_loop, daemon=True)
        self.monitor_thread.start()

    # NOTE: Stop monitoring in on_exit() function of DuringCallState
    def stop_monitor_loop(self):
        self.running = False
        if self.monitor_thread:
            self.monitor_thread.join(timeout=1.0)  # Shutdown the monitor thread.

    def request_sender_role(self, dev_ip):
        self.event_queue.put((EventType.REQUEST.value, dev_ip))

    def release_sender_role(self, dev_ip):
        self.event_queue.put((EventType.RELEASE.value, dev_ip))

    def _monitor_loop(self):
        while self.running:
            try:
                event_type, dev_ip = self.event_queue.get(timeout=0.5)
                self._process_event(event_type, dev_ip)
            except Empty:
                continue  # Timeout, check if still running

    def _process_event(self, evt_type, ip):
        # TODO: Role Manager logic goes here.
        print(f"Process event: {evt_type} for device {ip}")

        # TODO.
        timer_start = time.time()

        # TODO.
        match evt_type:
            case EventType.REQUEST.value:
                pass
            case EventType.RELEASE.value:
                pass


if __name__ == "__main__":  # Will only be executed in test environment.

    def publish_role_assignments(self, sender_ip, receiver_ip):
        # Callback from role manager
        print(f"intercom/broker/role_sender/{sender_ip}\n")
        print(f"intercom/broker/role_receiver/{receiver_ip}\n")

    test_ip_a = "192.168.178.85"
    test_ip_b = "192.168.178.87"

    rrm = RoomieRoleManager(test_ip_a, test_ip_b, publish_role_assignments)
    rrm.start_monitor_loop()

    while True:
        event = input(
            "Enter event type (request, release) or 'q' to quit test environment.\n"
        )

        match event:
            case "q":
                break

            case EventType.REQUEST.value:
                request_ip = input("Enter ip address of device:\n")
                rrm.request_sender_role(request_ip)

            case EventType.RELEASE.value:
                release_ip = input("Enter ip address of device:\n")
                rrm.release_sender_role(release_ip)

    rrm.stop_monitor_loop()


# class DuringCallState(State):
#     def __init__(self, calling_ip, accepting_ip, app=None):
#         super().__init__("DuringCall", app)
#         self.calling_ip = calling_ip
#         self.accepting_ip = accepting_ip

#         # Create role manager
#         self.role_manager = RoleManager(
#             calling_ip, accepting_ip, self._publish_role_assignments
#         )

#     def on_enter(self):
#         super().on_enter()
#         self.role_manager.start_monitor_loop()

#     def on_exit(self):
#         super().on_exit()
#         self.role_manager.stop_monitor_loop()

#     def _publish_role_assignments(self, sender_ip, receiver_ip):
#         # Callback from role manager
#         self.app.call_service(
#             "mqtt/publish", topic=f"intercom/broker/role_sender/{sender_ip}"
#         )
#         self.app.call_service(
#             "mqtt/publish", topic=f"intercom/broker/role_receiver/{receiver_ip}"
#         )'
