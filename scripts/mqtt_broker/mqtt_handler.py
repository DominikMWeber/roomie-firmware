import appdaemon.plugins.hass.hassapi as hass


class MQTTHandler(hass.Hass):

    def initialize(self):
        self.listen_event(self.handle_mqtt, "MQTT_MESSAGE")

    def handle_mqtt(self, event_name, data, kwargs):
        topic = data.get("topic", "")
        payload = data.get("payload", "")

        self.log(f"MQTT Message Received: {topic} -> {payload}")

        # Your logic here
        if topic == "home/livingroom/light":
            if payload.lower() == "on":
                self.call_service(
                    "mqtt/publish",
                    topic="home/livingroom/light/status",
                    payload="Light turned ON",
                )
            elif payload.lower() == "off":
                self.call_service(
                    "mqtt/publish",
                    topic="home/livingroom/light/status",
                    payload="Light turned OFF",
                )
