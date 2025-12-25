import pandas as pd
from sklearn.model_selection import train_test_split
from sklearn.ensemble import RandomForestClassifier
import joblib

# Load dataset
data = pd.read_csv("Finaldata-elderproject.csv")

# Convert to binary
# 0 = Normal Activity, 1 = Fall
data['fall_binary'] = data['fall'].apply(
    lambda x: 0 if x in ['walk', 'bend', 'normal'] else 1
)

X = data[['accel_x','accel_y','accel_z','heart_rate','spo2']]
y = data['fall_binary']

X_train, X_test, y_train, y_test = train_test_split(
    X, y, test_size=0.2, random_state=42
)

model = RandomForestClassifier(n_estimators=100)
model.fit(X_train, y_train)

joblib.dump(model, "fall_model.pkl")

print("✅ Binary Fall Detection Model Trained")
