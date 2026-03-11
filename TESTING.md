# TESTING.md
## Lab 7 – Vehicle Control System Functional Test Plan

**Test Method:** Black-box (external inputs and observable outputs only)
**Inputs:** Push button (PA0), gyro Y-axis board tilt
**Outputs:** Green LED (PG13), Red LED (PG14), LCD display

---

## Section 1 – Button Press Combinations

**Test 1.1 – Reset: verify initial state**
- Reset the board, hold still.
- **Expected:** LCD shows "Speed: 0 mph", arrow pointing up, label "Straight", no LEDs lit.
- **Actual:** Same as expected.

---

**Test 1.2 – Short press increments speed by 5 mph**
- One short press (<700 ms), board held still.
- **Expected:** LCD shows 5 mph. No LEDs lit.
- **Actual:** Same as expected.

---

**Test 1.3 – Multiple short presses accumulate correctly**
- 9 additional short presses (10 total from 0).
- **Expected:** LCD shows 50 mph. No LEDs lit.
- **Actual:** Same as expected.

---

**Test 1.4 – Long press decrements speed by 5 mph**
- From 50 mph, hold button >700 ms then release.
- **Expected:** LCD shows 45 mph. No LEDs lit.
- **Actual:** Same as expected.

---

**Test 1.5 – Speed floors at 0 mph**
- At 0 mph, perform a long press.
- **Expected:** LCD remains at 0 mph. No underflow or wrap-around.
- **Actual:** Same as expected.

---

**Test 1.6 – Green LED activates above 75 mph (straight)**
- Short press to 80 mph, board held still.
- **Expected:** Green LED ON. Red LED OFF.
- **Actual:** Same as expected.

---

**Test 1.7 – Green LED deactivates when speed returns to 75 mph**
- From 80 mph, one long press (-> 75 mph).
- **Expected:** Green LED OFF. LCD shows 75 mph.
- **Actual:** Same as expected.

---

## Section 2 – Gyro Direction (All 5 States)

*Start each test from board flat and still. Allow 1-2 seconds to settle between tests.*

**Test 2.1 – Straight**
- Hold board flat and motionless.
- **Expected:** Label "Straight", arrow pointing up, Red LED OFF.
- **Actual:** Same as expected.

---

**Test 2.2 – Slight Right**
- Slowly tilt right 10-30 degrees, hold.
- **Expected:** Label "Slight R", arrow at +45 degrees, Red LED OFF.
- **Actual:** Same as expected.

---

**Test 2.3 – Hard Right**
- Tilt right past 30 degrees, hold.
- **Expected:** Label "Hard Right", arrow at +90 degrees, Red LED OFF.
- **Actual:** Same as expected.

---

**Test 2.4 – Slight Left**
- Return to flat, then slowly tilt left 10-30 degrees, hold.
- **Expected:** Label "Slight L", arrow at -45 degrees, Red LED OFF.
- **Actual:** Same as expected.

---

**Test 2.5 – Hard Left**
- Tilt left past 30 degrees, hold.
- **Expected:** Label "Hard Left", arrow at -90 degrees, Red LED OFF.
- **Actual:** Same as expected.

---

**Test 2.6 – Return to Straight**
- From any turned position, return board to flat.
- **Expected:** Once angle drops below 5 degree hysteresis, label returns to "Straight", arrow points up.
- **Actual:** Same as expected.

---

## Section 3 – LED Alert Activation and Deactivation

**Test 3.1 – Green ON: speed > 75 mph straight**
- Short press to 80 mph, board flat.
- **Expected:** Green LED ON. Red LED OFF.
- **Actual:** Same as expected.

---

**Test 3.2 – Green OFF: speed back to 75 mph**
- One long press from 80 mph.
- **Expected:** Green LED OFF. Red LED OFF.
- **Actual:** Same as expected.

---

**Test 3.3 – Green ON: speed > 45 mph while turning**
- Set speed to 50 mph, tilt board right past 10 degrees.
- **Expected:** Green LED ON (50 > 45 mph turn limit). Red LED OFF.
- **Actual:** Same as expected.

---

**Test 3.4 – Green OFF: speed drops to 45 mph while turning**
- One long press from 50 mph while still tilted.
- **Expected:** Green LED OFF (45 mph is not strictly greater than limit). Turn still shown on LCD.
- **Actual:** Same as expected.

---

**Test 3.5 – Green OFF: return to straight below 75 mph**
- From 50 mph while turning (green ON), return board to flat.
- **Expected:** Green LED OFF. Red LED OFF.
- **Actual:** Same as expected.

---

**Test 3.6 – Red ON: continuous turning > 5 seconds**
- Tilt board to any non-straight position, hold for >5 seconds.
- **Expected:** Red LED turns ON after 5 seconds. Green LED unchanged.
- **Actual:** Same as expected.

---

**Test 3.7 – Red OFF: return to straight clears alert**
- After Test 3.6, return board to flat.
- **Expected:** Red LED OFF. Green LED unchanged.
- **Actual:** Same as expected.

---

**Test 3.8 – Red does not activate: turn < 5 seconds**
- Tilt board to non-straight, hold 3 seconds, return to flat.
- **Expected:** Red LED never illuminates.
- **Actual:** Same as expected.

---

**Test 3.9 – Both LEDs ON simultaneously**
- Set speed to 80 mph, tilt past 10 degrees, hold >5 seconds.
- **Expected:** Green LED ON (80 > 45 mph while turning). Red LED ON (>5 sec turning). Both lit.
- **Actual:** Same as expected.

---

**Test 3.10 – Both LEDs deactivate independently**
- From Test 3.9, return board to flat first.
- **Expected:** Red OFF, Green remains ON (80 > 75 mph).
- Long press to 75 mph.
- **Expected:** Green OFF. Both LEDs now OFF.
- **Actual:** Same as expected.

---

## Section 4 – LCD Display Accuracy

**Test 4.1 – Speed and direction display at reset**
- Reset board, hold still.
- **Expected:** "0 mph", "Straight", arrow up. No corruption.
- **Actual:** Same as expected.

---

**Test 4.2 – 3-digit speed display**
- Short press to 100 mph.
- **Expected:** LCD shows "100 mph" cleanly, no overlap or corruption.
- **Actual:** Same as expected.

---

**Test 4.3 – All 5 direction labels and arrows correct**
- Perform Tests 2.1-2.5 and verify label and arrow for each state.
- **Expected:**
  - Flat -> "Straight", arrow 12 o'clock
  - 10-30 degrees right -> "Slight R", arrow at 1:30
  - >30 degrees right -> "Hard Right", arrow at 3 o'clock
  - 10-30 degrees left -> "Slight L", arrow at 10:30
  - >30 degrees left -> "Hard Left", arrow at 9 o'clock
- **Actual:** Same as expected.

---

**Test 4.4 – Speed and direction fields are independent**
- Set speed to 50 mph, then tilt board. Verify speed field unchanged.
- Press button while tilted. Verify direction field unchanged.
- **Expected:** Each field updates independently with no cross-contamination.
- **Actual:** Same as expected.