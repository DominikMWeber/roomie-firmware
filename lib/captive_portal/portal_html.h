// Auto-generated file - DO NOT EDIT
// Generated from data/portal.html

#ifndef __PORTAL_HTML_H__
#define __PORTAL_HTML_H__

const char PORTAL_HTML[] = R"rawliteral(
<!DOCTYPE html>
<html lang="en">

<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Roomie WiFi Setup</title>
    <style>
        * {
            margin: 0;
            padding: 0;
            box-sizing: border-box;
        }

        body {
            font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, Oxygen, Ubuntu, Cantarell, sans-serif;
            background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
            min-height: 100vh;
            display: flex;
            justify-content: center;
            align-items: center;
            padding: 20px;
        }

        .container {
            background: white;
            border-radius: 10px;
            box-shadow: 0 10px 40px rgba(0, 0, 0, 0.2);
            padding: 40px;
            max-width: 400px;
            width: 100%;
        }

        .header {
            text-align: center;
            margin-bottom: 30px;
        }

        .header h1 {
            color: #333;
            font-size: 28px;
            margin-bottom: 10px;
        }

        .header p {
            color: #666;
            font-size: 14px;
        }

        .form-group {
            margin-bottom: 20px;
        }

        label {
            display: block;
            margin-bottom: 8px;
            color: #333;
            font-weight: 500;
            font-size: 14px;
        }

        input {
            width: 100%;
            padding: 12px 15px;
            border: 2px solid #e0e0e0;
            border-radius: 5px;
            font-size: 14px;
            transition: border-color 0.3s ease;
        }

        input:focus {
            outline: none;
            border-color: #667eea;
        }

        button {
            width: 100%;
            padding: 12px;
            background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
            color: white;
            border: none;
            border-radius: 5px;
            font-size: 16px;
            font-weight: 600;
            cursor: pointer;
            transition: transform 0.2s ease;
        }

        button:hover {
            transform: translateY(-2px);
            box-shadow: 0 5px 20px rgba(102, 126, 234, 0.4);
        }

        button:active {
            transform: translateY(0);
        }

        .message {
            display: none;
            padding: 12px;
            border-radius: 5px;
            margin-bottom: 20px;
            font-size: 14px;
        }

        .message.success {
            background: #d4edda;
            color: #155724;
            border: 1px solid #c3e6cb;
            display: block;
        }

        .message.error {
            background: #f8d7da;
            color: #721c24;
            border: 1px solid #f5c6cb;
            display: block;
        }

        .info {
            background: #e7f3ff;
            border-left: 4px solid #667eea;
            padding: 12px;
            border-radius: 4px;
            margin-top: 20px;
            font-size: 12px;
            color: #0066cc;
        }
    </style>
</head>

<body>
    <div class="container">
        <div class="header">
            <h1>🏠 Roomie</h1>
            <p>WiFi Configuration</p>
        </div>

        <div id="message" class="message"></div>

        <form id="wifiForm">
            <div class="form-group">
                <label for="ssid">WiFi Network (SSID)</label>
                <input type="text" id="ssid" name="ssid" placeholder="Enter your WiFi network name" required>
            </div>

            <div class="form-group">
                <label for="password">WiFi Password</label>
                <input type="password" id="password" name="password" placeholder="Enter your WiFi password" required>
            </div>

            <button type="submit">Connect to WiFi</button>
        </form>

        <div class="info">
            💡 After connecting, Roomie will join your WiFi network and be ready for setup.
        </div>
    </div>

    <script>
        document.getElementById('wifiForm').addEventListener('submit', async function (e) {
            e.preventDefault();

            const ssid = document.getElementById('ssid').value.trim();
            const password = document.getElementById('password').value;
            const messageEl = document.getElementById('message');

            if (!ssid || !password) {
                messageEl.textContent = 'Please enter both SSID and password';
                messageEl.className = 'message error';
                return;
            }

            try {
                const response = await fetch('/api/configure', {
                    method: 'POST',
                    headers: {
                        'Content-Type': 'application/json',
                    },
                    body: JSON.stringify({
                        ssid: ssid,
                        password: password
                    })
                });

                if (response.ok) {
                    messageEl.textContent = 'WiFi credentials saved! Connecting...';
                    messageEl.className = 'message success';

                    // Disable form
                    document.getElementById('wifiForm').style.opacity = '0.5';
                    document.getElementById('wifiForm').style.pointerEvents = 'none';

                    // Redirect after 3 seconds
                    setTimeout(() => {
                        window.location.href = '/';
                    }, 3000);
                } else {
                    const error = await response.text();
                    messageEl.textContent = 'Error: ' + (error || 'Failed to save credentials');
                    messageEl.className = 'message error';
                }
            } catch (error) {
                messageEl.textContent = 'Connection error: ' + error.message;
                messageEl.className = 'message error';
            }
        });
    </script>
</body>

</html>
)rawliteral";

#endif // __PORTAL_HTML_H__
