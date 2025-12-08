"""@file roomie_mqtt_handler.py

@brief MQTT event handler and state machine for ESP32 intercom system.
This module implements a finite state machine that manages intercom call states
and coordinates with RoomieRoleManager for half-duplex voice communication
between ESP32 devices via MQTT messaging.

@par State Machine Architecture:
- ReadyState: System ready to accept incoming calls
- CallingState: Device initiated outgoing call, waiting for response
- DuringCallState: Active call session with role-based audio transmission

@par MQTT Topic Structure:
- Device Topics: intercom/dev/{event}/{device_ip}
- Broker Topics: intercom/broker/{response}/{device_ip}
- Role Topics: intercom/broker/role_{sender|receiver}/{device_ip}

@par Integration Points:
- AppDaemon/Home Assistant environment for MQTT communication
- RoomieRoleManager for coordinating sender/receiver roles during calls
- Push-to-Talk events for role switching
- Home Assistant sensor updates for call status tracking

@par Threading Model:
The main event processing runs in AppDaemon's thread context, while
RoomieRoleManager operates its own background thread for role management.

@par
COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
"""

from abc import ABC, abstractmethod
import re
import json

from RoomieRoleManager import RoomieRoleManager

try:
    import appdaemon.plugins.hass.hassapi as hass  # On Home Assistant import AppDaemon
except ImportError:
    # In test environment use dummy hass class to emulate HA environment.
    class hass:
        class Hass:
            def get_plugin_api(self, plugin):
                print(f"[DummyAPI] Get HASS Plugin API.")

            def log(self, msg):
                print(f"[DummyLog] {msg}")

            def call_service(self, service, **kwargs):
                print(f"[DummyService] {service} {kwargs}")

            def listen_event(self, cb, event):
                print(f"[DummyListen] {event} -> {cb.__name__}")


# TODO: +++ Handle more than 2 devices, ensure robustness

TOPIC_BASE = "intercom"
TOPIC_DEV = f"{TOPIC_BASE}/dev"
TOPIC_BROKER = f"{TOPIC_BASE}/broker"

EVT_CALLING = "calling"
EVT_ACCEPT = "accept"
EVT_REJECT = "reject"

EVT_TALK_REQUEST = "talk_request"
EVT_TALK_RELEASE = "talk_release"
# NOTE:
# These events are used for **parsing** the device messages.
# The **response** topic for the broker is hardcoded in the MQTT publish function and not listed here.


class State(ABC):
    def __init__(self, name, app=None):
        self.name = name
        self.app = app  # Reference to AppDaemon instance

    def on_enter(self):
        self.log(f"Entering {self.name} state.")

    def on_exit(self):
        self.log(f"Exiting {self.name} state.")

    def log(self, msg):
        if self.app:
            self.app.log(msg)
        else:
            print(msg)

    @abstractmethod
    def handle_event(self, event: dict):
        pass


class ReadyState(State):

    def __init__(self, app=None):
        super().__init__("Ready", app)

    def handle_event(self, event: dict):

        if event["topic"] == EVT_CALLING:
            return CallingState(event["ip_source"], self.app)

        return None

    def on_enter(self):
        super().on_enter()
        if self.app:
            self.app.set_state("sensor.roomie_status", state=self.name)


class CallingState(State):

    def __init__(self, calling_ip, app=None):
        super().__init__("Calling", app)
        self.calling_ip = calling_ip

    def handle_event(self, event: dict):
        if event["topic"] == EVT_ACCEPT:
            if event["ip_source"] != self.calling_ip:
                return DuringCallState(self.calling_ip, event["ip_source"], self.app)

        elif event["topic"] == EVT_REJECT:
            if self.app:
                self.app.call_service(
                    "mqtt/publish",
                    topic=f"{TOPIC_BROKER}/{EVT_REJECT}/{event['ip_source']}",
                )
                self.log(
                    f"MQTT: Published {TOPIC_BROKER}/{EVT_REJECT}/{event['ip_source']}"
                )

            return ReadyState(self.app)  # Change to "Ready" regardless of source

        return None

    def on_enter(self):
        super().on_enter()
        if self.app:
            self.app.call_service(
                "mqtt/publish",
                topic=f"{TOPIC_BROKER}/{EVT_CALLING}/{self.calling_ip}",
            )
            self.log(f"MQTT: Published {TOPIC_BROKER}/{EVT_CALLING}/{self.calling_ip}")

            self.app.set_state("sensor.roomie_status", state=self.name)


class DuringCallState(State):

    def __init__(self, calling_ip, accepting_ip, app=None):

        super().__init__("DuringCall", app)

        # Both devices in a connection:
        self.calling_ip = calling_ip
        self.accepting_ip = accepting_ip

        # Initialize Role Manager to ensure Half-Duplex Communication.
        self.role_manager = RoomieRoleManager(
            self.calling_ip, self.accepting_ip, self.publish_role_assignments
        )

    def publish_role_assignments(self, device_roles):
        if self.app:
            for ip, role in device_roles.items():
                self.app.call_service(
                    "mqtt/publish",
                    topic=f"{TOPIC_BROKER}/role_{role}/{ip}",  # TODO: Put topic at top of file (Optional)
                )
                self.log(f"MQTT: Published role assignment {role} to {ip}")

    def handle_event(self, event: dict):
        if event["topic"] == EVT_REJECT:
            # Inform device which got rejected by remote device:
            if self.app:
                self.app.call_service(
                    "mqtt/publish",
                    topic=f"{TOPIC_BROKER}/{EVT_REJECT}/{event['ip_source']}",
                )
                self.log(
                    f"MQTT: Published {TOPIC_BROKER}/{EVT_REJECT}/{event['ip_source']}"
                )

            return ReadyState(self.app)  # Change to "Ready" regardless of source

        elif event["topic"] == EVT_TALK_REQUEST:
            # Device requests sender role.
            self.role_manager.request_sender_role(event["ip_source"])
            self.log(f"MQTT: {event["ip_source"]} published Talk request event.")
            return self  # Stay in DuringCall state

        elif event["topic"] == EVT_TALK_RELEASE:
            # Device releases sender role.
            self.role_manager.release_sender_role(event["ip_source"])
            self.log(f"MQTT: {event["ip_source"]} published Talk release event.")
            return self  # Stay in DuringCall state

        return None

    def on_enter(self):
        super().on_enter()
        if self.app:
            self.app.call_service(
                "mqtt/publish",
                topic=f"{TOPIC_BROKER}/{EVT_ACCEPT}/{self.accepting_ip}",
            )
            self.log(f"MQTT: Published {TOPIC_BROKER}/{EVT_ACCEPT}/{self.accepting_ip}")

            self.app.set_state("sensor.roomie_status", state=self.name)

        # Start role manager monitor loop to listen for sender requests or releases (half-duplex communication).
        self.role_manager.start_monitor_loop()

    def on_exit(self):
        super().on_exit()
        self.cleanup()  # Cleanup RoleManager object

    def cleanup(self):  # Explicit desctructur to free role manager object
        if hasattr(self, "role_manager"):
            self.role_manager.stop_monitor_loop()
            self.role_manager = None  # Remove reference to kill object


class StateMachine:

    def __init__(self, initial_state: State, app=None):
        # Enter initial state.
        self.current_state = initial_state
        self.app = app
        self.current_state.on_enter()

    def dispatch(self, event: dict):

        if self.app:
            self.app.log(f"Incoming MQTT Message: {event}")
        else:
            print(f"Incoming MQTT Message: {event}")

        new_state = self.current_state.handle_event(event)

        if new_state and new_state is not self.current_state:
            self.current_state.on_exit()
            self.current_state = new_state
            self.current_state.on_enter()
        elif new_state is None:
            msg = f"No transition from {self.current_state.name} on event '{event}'."
            if self.app:
                self.app.log(msg)
            else:
                print(msg)
        else:
            # New state is previous state. Don't do anything.
            pass


class MQTTHandler(hass.Hass):

    def initialize(self):
        """Init function for AppDaemon environment. Will be called by AppDaemon automatically."""
        try:
            self.listen_event(self.handle_mqtt, "intercom_mqtt_message")

        except Exception as e:
            self.log(f"Error initializing MQTT API through HA plugin: {e}")

        # Kick off statemachine.
        self.sm = StateMachine(ReadyState(self), self)

        # Compile regex for parsing MQTT data.
        self.regex_ip_src = re.compile(r".*/.*/.*/(.*)")
        self.regex_event = re.compile(rf"{re.escape(TOPIC_DEV)}/(.*)/")

        try:
            with open("/config/appdaemon/apps/devices.json") as f:
                self.devices = json.load(f)
        except Exception as e:
            self.log(f"Error loading devices.json: {e}")
            self.devices = []

    def handle_mqtt(self, event_name=None, data=None, kwargs=None):

        self.log(f"Incoming MQTT message received.")

        topic = (
            data.get("topic") if isinstance(data, dict) else data
        )  # In test environment data is a string, not a dict.

        if not topic:
            return

        # Convert incoming MQTT data to event info dict.
        event = self._data_to_event(topic)

        if not event:
            self.log(f"Unknown Topic: {topic}")
            return

        # Dispatch statemachine.
        self.sm.dispatch(event)

    def _data_to_event(self, data):
        # Apply regex for retrieving event info.
        mo_topic = self.regex_event.search(data)
        mo_ip_src = self.regex_ip_src.search(data)

        # Store event info in dict.
        if not (mo_topic and mo_ip_src):
            return None

        return {
            "topic": mo_topic.group(1),
            "ip_source": mo_ip_src.group(1),
        }


if __name__ == "__main__":  # Will only be executed in test environment.

    # Read device information from config file.
    with open("devices.json") as f:
        devices = json.load(f)

    test_messages = (
        "intercom/dev/calling/192.168.178.87",
        "intercom/dev/accept/192.168.178.85",
        "intercom/dev/reject/192.168.178.87",
        "intercom/dev/calling/192.168.178.87",
        "intercom/dev/reject/192.168.178.85",
        "intercom/dev/calling/192.168.178.85",
        "intercom/dev/accept/192.168.178.87",
        "intercom/dev/accept/192.168.178.87",
        "intercom/dev/accept/192.168.178.85",
        "intercom/dev/reject/192.168.178.85",
        "intercom/dev/calling/192.168.178.85",
        "intercom/dev/reject/192.168.178.87",
        "intercom/dev/calling/192.168.178.85",
        "intercom/dev/accept/192.168.178.85",
    )

    # Start MQTT Handler.
    mqtt = MQTTHandler()
    mqtt.initialize()

    for test_msg in test_messages:
        mqtt.handle_mqtt(data=test_msg)
        input()
