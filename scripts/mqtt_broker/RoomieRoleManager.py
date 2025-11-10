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


SENDER_ROLE = "sender"
RECEIVER_ROLE = "receiver"


class RoomieRoleManager:

    def __init__(self, dev_a_ip, dev_b_ip, cb_notify_devs):
        """
        Initialize role manager with two devices and notification callback.
        NOTE: Create RoomieRoleManager object when creating the DuringCallState object.
        """
        # Device IP addresses and roles.
        self.devices = {dev_a_ip: RECEIVER_ROLE, dev_b_ip: RECEIVER_ROLE}

        # Callback function to notify devices when role change happened.
        self.cb_notify_devs = cb_notify_devs

        # Monitor thread.
        self.event_queue = queue.Queue(
            maxsize=100
        )  # Bounded queue to prevent memory leaks
        self.monitor_thread = None
        self.running = False
        self.protected_time = 0

    def start_monitor_loop(self):
        """
        Start the background monitor thread for processing role events.
        NOTE: Start monitoring in on_enter() function of DuringCallState.
        """
        if self.monitor_thread is not None and self.monitor_thread.is_alive():
            print("[RoomieRoleManager] Monitor thread already running")
            return

        self.running = True
        self.monitor_thread = threading.Thread(target=self._monitor_loop, daemon=True)
        self.monitor_thread.start()

    def stop_monitor_loop(self):
        """
        Stop the background monitor thread and clean up resources.
        NOTE: Stop monitoring in on_exit() function of DuringCallState
        """
        self.running = False
        if self.monitor_thread and self.monitor_thread.is_alive():
            self.monitor_thread.join(timeout=1.0)  # Shutdown the monitor thread.
            if self.monitor_thread.is_alive():
                print(
                    "[RoomieRoleManager] Warning: Monitor thread did not shut down cleanly"
                )

    def request_sender_role(self, dev_ip):
        """Queue a sender role request for the specified device."""
        try:
            self.event_queue.put((EventType.REQUEST.value, dev_ip), block=False)
        except queue.Full:
            print(
                f"[RoomieRoleManager] Event queue full, dropping REQUEST from {dev_ip}"
            )

    def release_sender_role(self, dev_ip):
        """Queue a sender role release for the specified device."""
        try:
            self.event_queue.put((EventType.RELEASE.value, dev_ip), block=False)
        except queue.Full:
            print(
                f"[RoomieRoleManager] Event queue full, dropping RELEASE from {dev_ip}"
            )

    def _safe_callback(self, device_roles):
        """Safely call the notification callback with exception handling."""
        try:
            self.cb_notify_devs(device_roles)
        except Exception as e:
            # Log error but don't crash the role manager
            print(f"[RoomieRoleManager] Callback error: {e}")

    def _monitor_loop(self):
        """Main event processing loop running in background thread."""
        while self.running:
            try:
                event_type, dev_ip = self.event_queue.get(timeout=0.5)
                self._process_event(event_type, dev_ip)
            except Empty:
                continue  # Timeout, check if still running

    def _process_event(self, evt_type, ip):
        """Process role management events and update device states accordingly."""
        # Check if IP address is known.
        if ip not in self.devices.keys():
            return

        # ++++++ Currently no sender, both devices in receiver role. ++++++
        if SENDER_ROLE not in self.devices.values():
            if evt_type == EventType.REQUEST.value:
                self.protected_time = time.monotonic()
                self.devices[ip] = SENDER_ROLE

                # Notify devices of role change
                self._safe_callback(self.devices)
            else:
                # No need to ask for RELEASE since nobody is talking. Skip.
                pass

        # ++++++ Device is already in sender role. ++++++
        elif self.devices[ip] == SENDER_ROLE:
            if evt_type == EventType.RELEASE.value:
                # Set all devices to receiver role
                for device_ip in self.devices:
                    self.devices[device_ip] = RECEIVER_ROLE

                # Both devices are now receivers
                self._safe_callback(self.devices)
            else:
                # No need to ask for REQUEST event, since device is already in sender role. Skip.
                pass

        # ++++++ Device is in receiver role. ++++++
        else:
            if evt_type == EventType.REQUEST.value:
                if (
                    time.monotonic() - self.protected_time
                    >= PROTECTED_SPEAKING_DURATION_S
                ):
                    # Change roles since protected period expired.
                    self.protected_time = time.monotonic()

                    # Set all devices to receiver first, then set requesting device to sender
                    for device_ip in self.devices:
                        self.devices[device_ip] = RECEIVER_ROLE
                    self.devices[ip] = SENDER_ROLE

                    # Notify devices of role change
                    self._safe_callback(self.devices)
                else:
                    # Device is not allowed to interrupt the other device. Skip.
                    pass


if __name__ == "__main__":  # Will only be executed in test environment.

    def publish_role_assignments(device_roles):
        for ip, role in device_roles.items():
            print(f"intercom/broker/role_{role}/{ip}")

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
#         self.role_manager = class RoomieRoleManager:(
#             calling_ip, accepting_ip, self._publish_role_assignments
#         )

#     def on_enter(self):
#         super().on_enter()
#         self.role_manager.start_monitor_loop()

#     def on_exit(self):
#         super().on_exit()
#         self.role_manager.stop_monitor_loop()

#     def _publish_role_assignments(device_roles):
#         for ip, role in device_roles.items():
#             print(f"intercom/broker/role_{role}/{ip}")
