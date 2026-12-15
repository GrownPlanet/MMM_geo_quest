# MMM GeoQuest

MMM GeoQuest is an interactive navigation game where players enter a word and a difficulty level. The Arduino-based navigator guides the player along intermediate points towards the final destination.

## How to run

1. Clone the repository:
   ```bash
   git clone git@github.ugent.be:tdhandsc/MMM_GeoQuest.git
   ```

2. Initialize the submodules:
   ```bash
   git submodule update --init --recursive
   ```
   If this fails, clone [GPath](https://github.ugent.be/tdhandsc/gpath) separately into the repository.

3. Upload the Arduino code:
,  Build and upload the code in `arduino/navigator` (this can be done with [arduino IDE](https://www.arduino.cc/en/software/) or [arduino cli](https://docs.arduino.cc/arduino-cli/)).

   Required Arduino libraries:
   - `Arduino_BMI270_BMM150`
   - `LiquidCrystal I2C`
   - `Adafruit GFX Library`
   - `Adafruit GPS Library`
   - `Adafruit SSD1306`
   - `PubSubClient`
   - `WiFiEspAT`

4. **Start the pathfinding server:**

   Make sure [Go](https://go.dev/) is installed. Navigate to the `gpath` directory and run:
   ```bash
   go run ./cmd/server gent.osm.pbf
   ```

5. **Run the main Python application:**

   Optionally, create a virtual environment, then install the dependencies and start the application:
   ```bash
   pip install -r requirements.txt
   python computer/main.py
   ```

## How to use

Enter a word and select a difficulty level on the start screen. The Arduino navigator will then guide you through the generated intermediate points towards the final destination.

## Contributions

- Fons: Implementation of the scoring system.
- Siebe: Difficulty selection and calculation, route map generation, UI development and communication with the pathfinding service.
- Pepijn: Development of the Arduino code and navigation system.
- Timo: Development of GPath, the Go-based shortest-path generation service, and major parts of the main Python application.
