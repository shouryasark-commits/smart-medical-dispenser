import streamlit as st
import serial
import time
import uuid
import json
import os
import datetime 

# Set up page configuration
st.set_page_config(page_title="Smart Med Dispenser", layout="centered")

st.title("💊 Smart Medical Dispenser")

now = datetime.datetime.now()
date_str = now.strftime("%A, %B %d, %Y")
time_str = now.strftime("%I:%M %p")

# Styled container with grey border and rounded edges
st.markdown(
    f"""
    <div style='
        border: 1px solid #6c757d; 
        border-radius: 8px; 
        padding: 10px 15px; 
        display: inline-block; 
        background-color: rgba(108, 117, 125, 0.1);
    '>
        <p style='font-size: 1.25rem; font-weight: 600; color: #00FF7F; margin: 0;'>
            {date_str} &nbsp;
        </p>
    </div>
    """, 
    unsafe_allow_html=True
)
with st.sidebar:
    st.radio(label="Everyday Schedule", options=["Daily Schedule"])
    # st.radio(label="Specific Day Schedule", options=["Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"])
st.divider()
st.subheader("Your Daily Schedule")
sections_config = {
    "morning": {"title": "Morning (6:00am to 12:00pm)", "dropdown": ["AM", "PM"]},
    "afternoon": {"title": "Afternoon (12:01pm to 5:00pm)", "dropdown": ["PM"]},
    "evening": {"title": "Evening (5:01pm to 9:00pm)", "dropdown": ["PM"]},
    "night": {"title": "Night (9:01pm to 5:59am)", "dropdown": ["PM", "AM"]}
}
                
if "ser" not in st.session_state:
    st.session_state.ser = None

# Define the JSON filename
JSON_FILE = "medicine_schedule.json"

# Initialize session state rows first so they exist before loading JSON check
for section in sections_config:
    if f"{section}_rows" not in st.session_state:
        st.session_state[f"{section}_rows"] = []

# ---------JSON LOGIC TO LOAD DATA FROM JSON DB FILE (Only on initial load)-------
# We check a flag so it doesn't overwrite active user edits on every rerun
if "data_loaded" not in st.session_state:
    st.session_state.data_loaded = True
    if os.path.exists(JSON_FILE):
        try:
            with open(JSON_FILE, "r") as f:
                saved_data = json.load(f)
                
            mapping_keys = {"Morning": "morning", "Afternoon": "afternoon", "Evening": "evening", "Night": "night"}
            
            for json_key, state_key in mapping_keys.items():
                if json_key in saved_data and saved_data[json_key]:
                    loaded_rows = []
                    for entry in saved_data[json_key]:
                        t_val = entry.get("time", "08:00")
                        p_val = entry.get("period", "AM")
                        for med in entry.get("medicines", [""]):
                            loaded_rows.append({"id": str(uuid.uuid4()), "med_name": med, "time": t_val, "ampm": p_val})
                    if loaded_rows:
                        st.session_state[f"{state_key}_rows"] = loaded_rows
        except Exception as e:
            st.error(f"Error loading JSON file: {e}")
# --------------------------------------------------------------------------------------------

# Function to add a row dynamically
def add_row(section):
    st.session_state[f"{section}_rows"].append(
        {"id": str(uuid.uuid4()), "med_name": "", "time": "12:00", "ampm": sections_config[section]["dropdown"][0]}
    )

# Function to remove a row dynamically & clear stale session state keys
def remove_row(section, index):
    if index < len(st.session_state[f"{section}_rows"]):
        removed_row = st.session_state[f"{section}_rows"].pop(index)
        uid = removed_row["id"]
        
        # Clear widget keys from st.session_state to prevent state caching bugs
        for key_prefix in ["name_", "time_", "ampm_"]:
            widget_key = f"{key_prefix}{uid}"
            if widget_key in st.session_state:
                del st.session_state[widget_key]

# Render UI sections matching your blueprint
for key, info in sections_config.items():
    st.markdown(f"### {info['title']}")
    
    # + Add button under each heading
    if st.button(f"+ Add Medicine", key=f"add_{key}"):
        add_row(key)
        st.rerun()
    
    # Header layout mimicking a table
    col_header1, col_header2, col_header3, col_header4 = st.columns([3, 2, 2, 1])
    col_header1.markdown("**Med-name**")
    col_header2.markdown("**Time (HH:MM)**")
    col_header3.markdown("**AM / PM**")
    col_header4.markdown("**Action**")

    # Render inputs row by row
    rows = st.session_state[f"{key}_rows"]
    if len(rows) == 0:
        st.info("📭 Empty schedule. Click '+ Add Medicine' to create one.")
    else:
        for i, row in enumerate(rows):
            uid = row["id"]
            c1, c2, c3, c4 = st.columns([3, 2, 2, 1])
            
            # Medicine Name Input (Bound directly to session state via key)
            name_key = f"name_{uid}"
            if name_key not in st.session_state:
                st.session_state[name_key] = row["med_name"]

            row["med_name"] = c1.text_input(
                label=f"Med Name {key}_{i}", 
                value=row["med_name"], 
                key=name_key, 
                label_visibility="collapsed",
                placeholder="e.g. Aspirin"
            )
            
            # Time Input
            time_key = f"time_{uid}"
            if time_key not in st.session_state:
                st.session_state[time_key] = row["time"]

            row["time"] = c2.text_input(
                label=f"Time {key}_{i}", 
                value=row["time"], 
                key=time_key, 
                label_visibility="collapsed",
                placeholder="HH:MM"
            )
            
            # Dropdown selection
            ampm_key = f"ampm_{uid}"
            if len(info["dropdown"]) > 1:
                if ampm_key not in st.session_state:
                    st.session_state[ampm_key] = row["ampm"]

                row["ampm"] = c3.selectbox(
                    label=f"AM/PM {key}_{i}", 
                    options=info["dropdown"], 
                    index=info["dropdown"].index(row["ampm"]) if row["ampm"] in info["dropdown"] else 0, 
                    key=ampm_key, 
                    label_visibility="collapsed"
                )
            else:
                row["ampm"] = info["dropdown"][0]
                c3.markdown(f"**{row['ampm']}**")
            
            # Delete row button
            if c4.button("❌", key=f"del_{uid}"):
                remove_row(key, i)
                
                # Update JSON immediately
                try:
                    if os.path.exists(JSON_FILE):
                        with open(JSON_FILE, "r") as f:
                            json_data = json.load(f)

                        section_map_reverse = {
                            "morning": "Morning",
                            "afternoon": "Afternoon",
                            "evening": "Evening",
                            "night": "Night"
                        }

                        json_section = section_map_reverse[key]
                        updated_entries = []

                        for entry in json_data.get(json_section, []):
                            entry_time = entry["time"]
                            entry_period = entry["period"]

                            updated_meds = [
                                med for med in entry["medicines"]
                                if not (
                                    med == row["med_name"]
                                    and entry_time == row["time"]
                                    and entry_period == row["ampm"]
                                )
                            ]

                            if updated_meds:
                                updated_entries.append({
                                    "time": entry_time,
                                    "period": entry_period,
                                    "medicines": updated_meds
                                })

                        json_data[json_section] = updated_entries

                        with open(JSON_FILE, "w") as f:
                            json.dump(json_data, f, indent=4)

                except Exception as e:
                    st.error(f"JSON update error: {e}")

                st.rerun()

    st.markdown("---")

# Serial Port Settings in Sidebar
st.sidebar.header("Serial Communication Options")
com_port = st.sidebar.text_input("COM Port", value="COM3") 
baud_rate = st.sidebar.selectbox("Baud Rate", options=[115200, 9600], index=0)

# Connect Button in Sidebar
if st.sidebar.button("Connect to Serial Port"):
    try:
        test_ser = serial.Serial(com_port, baud_rate, timeout=1)
        time.sleep(2)
        test_ser.close()
        st.sidebar.success(f"Successfully connected to {com_port}!")
    except Exception as e:
        st.sidebar.error(f"Connection failed: {e}")

# Bottom Confirm Button to transmit to ESP32
if st.button("Confirm & Send to Dispenser", type="primary", use_container_width=True):
    payload_lines = []
    
    # Collect data from all sections
    for section in sections_config:
        for row in st.session_state[f"{section}_rows"]:
            med_name = row["med_name"].strip()
            time_val = row["time"].strip()
            ampm = row["ampm"].strip()
            
            if med_name and time_val:
                formatted_string = f"{med_name} {time_val} {ampm}"
                payload_lines.append(formatted_string)

    if not payload_lines:
        st.warning("Please fill in at least one medicine entry before confirming.")
    else:
        st.success("Preparing to send schedules to ESP32:")
        for line in payload_lines:
            st.code(line)
            
        json_output = {
            "Morning": [],
            "Afternoon": [],
            "Evening": [],
            "Night": []
        }
        
        section_map = {
            "morning": "Morning",
            "afternoon": "Afternoon",
            "evening": "Evening",
            "night": "Night"
        }
        
        for section, json_key in section_map.items():
            time_groups = {}
            for row in st.session_state[f"{section}_rows"]:
                med_name = row["med_name"].strip()
                time_val = row["time"].strip()
                ampm = row["ampm"].strip()
                
                if med_name and time_val:
                    key = (time_val, ampm)
                    if key not in time_groups:
                        time_groups[key] = []
                    time_groups[key].append(med_name)
                    
            for (t_val, p_val), meds in time_groups.items():
                json_output[json_key].append({
                    "time": t_val,
                    "period": p_val,
                    "medicines": meds
                })

        try:
            with open("medicine_schedule.json", "w") as f:
                json.dump(json_output, f, indent=4)
            st.success("Schedule successfully saved to 'medicine_schedule.json'!")
        except Exception as e:
            st.error(f"Failed to save JSON file: {e}")

        # Send over Serial to ESP32
        try:
            ser = serial.Serial(com_port, baud_rate, timeout=2)
            ser.dtr = False
            ser.rts = False

            time.sleep(3)
            
            ser.write("CLEAR\n".encode())
            time.sleep(0.5)

            for line in payload_lines:
                ser.write((line + "\r\n").encode('utf-8'))
                time.sleep(1)
                
            ser.close()
            st.balloons()
            st.success("All schedules successfully transmitted to ESP32!")
        except Exception as e:
            st.error(f"Failed to connect to Serial Port ({com_port}): {e}")
