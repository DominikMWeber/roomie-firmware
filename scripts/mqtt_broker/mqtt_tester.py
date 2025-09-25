from abc import ABC, abstractmethod
import re
import json

messages = [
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
]


class State(ABC):
    def __init__(self, name):
        self.name = name

    def on_enter(self):
        print(f"Entering {self.name} state.")

    def on_exit(self):
        print(f"Exiting {self.name} state.\n")

    @abstractmethod
    def handle_event(self, event: dict):
        pass


class ReadyState(State):

    def __init__(self):
        super().__init__("Ready")

    def handle_event(self, event: dict):

        if event["topic"] == "calling":
            return CallingState(event["ip_source"])

        return None

    def on_enter(self):
        super().on_enter()

        # TODO: Set sensor state to "Ready"


class CallingState(State):

    def __init__(self, calling_ip):

        super().__init__("Calling")
        self.calling_ip = calling_ip

    def handle_event(self, event: dict):

        if event["topic"] == "accept":
            if event["ip_source"] != self.calling_ip:
                return DuringCallState(self.calling_ip, event["ip_source"])

        elif event["topic"] == "reject":
            # TODO: Implement publishing
            print(f"MQTT: Published 'intercom/broker/reject/{event["ip_source"]}'")

            return ReadyState()  # Change to "Ready" regardless of source

        return None

    def on_enter(self):
        super().on_enter()

        # Notify devices about a calling device.
        # for dev in devices:
        #     if dev["ip"] != self.calling_ip:  # Skip calling device.
        #         # TODO: Implement publishing
        #         print(f"MQTT: Published 'intercom/broker/calling/{dev["ip"]}'")
        print(f"MQTT: Published 'intercom/broker/calling/{self.calling_ip}'")

        # TODO: Set sensor state to "Calling"


class DuringCallState(State):

    def __init__(self, calling_ip, accepting_ip):

        super().__init__("DuringCall")

        # Both devices in a connection:
        self.calling_ip = calling_ip
        self.accepting_ip = accepting_ip

    def handle_event(self, event: dict):

        if event["topic"] == "reject":
            # Inform device which got rejected by remote device:
            if event["ip_source"] == self.calling_ip:
                # TODO: Implement publishing
                print(f"MQTT: Published 'intercom/broker/reject/{self.calling_ip}'")
            elif event["ip_source"] == self.accepting_ip:
                # TODO: Implement publishing
                print(f"MQTT: Published 'intercom/broker/reject/{self.accepting_ip}'")

            return ReadyState()  # Change to "Ready" regardless of source

        return None

    def on_enter(self):
        super().on_enter()
        # TODO: Implement publishing
        print(f"MQTT: Published 'intercom/broker/accept/{self.accepting_ip}'")
        # TODO: Set sensor state to "During Call"


class StateMachine:

    def __init__(self, initial_state: State):
        # Enter initial state.
        self.current_state = initial_state
        self.current_state.on_enter()

    def dispatch(self, event: dict):

        print(f"Event: {event}")
        new_state = self.current_state.handle_event(event)

        if new_state:
            self.current_state.on_exit()
            self.current_state = new_state
            self.current_state.on_enter()
        else:
            print(f"No transition from {self.current_state.name} on event '{event}'.")


class MQTTHandler:

    def __init__(self):
        # Kick off statemachine.
        self.sm = StateMachine(ReadyState())

        # Compile regex for parsing MQTT data.
        self.regex_ip_src = re.compile(r".*/.*/.*/(.*)")
        self.regex_event = re.compile(r"intercom/dev/(.*)/")

    def handle_mqtt(self, data):
        # Convert incoming MQTT data to event info dict.
        topic = data
        event = self._data_to_event(topic)

        # Dispatch statemachine.
        self.sm.dispatch(event)

    def _data_to_event(self, data):
        # Apply regex for retrieving event info.
        mo_topic = self.regex_event.search(data)
        mo_ip_src = self.regex_ip_src.search(data)

        # Store event info in dict.
        event = dict()
        event["topic"] = mo_topic.group(1)
        event["ip_source"] = mo_ip_src.group(1)

        return event


# >>>>>>>>>>>>>>>>> Emulate main loop here.

# Read device information from config file.
with open("devices.json") as f:
    devices = json.load(f)

# Start MQTT Handler.
mqtt = MQTTHandler()

for message in messages:
    mqtt.handle_mqtt(message)
