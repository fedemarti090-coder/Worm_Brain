from scipy.io import loadmat

data = loadmat("celegans277.mat")  # sostituisci con il tuo nome file
print(data.keys())