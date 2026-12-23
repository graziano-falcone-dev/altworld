REM generato da scripts/genart.py: porte delle case (entrare e uscire)
SUB ON_STEP_entra_locanda()
    r% = TELEPORT(ACTOR(), 7, 89)
    GAMELOG("la locanda: parla col locandiere al bancone")
END SUB
SUB ON_STEP_esci_locanda()
    r% = TELEPORT(ACTOR(), 30, 36)
END SUB
SUB ON_STEP_entra_casa()
    r% = TELEPORT(ACTOR(), 19, 88)
    GAMELOG("una casa del villaggio")
END SUB
SUB ON_STEP_esci_casa()
    r% = TELEPORT(ACTOR(), 48, 36)
END SUB
SUB ON_STEP_entra_cappella()
    r% = TELEPORT(ACTOR(), 10, 100)
    GAMELOG("la cappella: luogo consacrato")
END SUB
SUB ON_STEP_esci_cappella()
    r% = TELEPORT(ACTOR(), 36, 31)
END SUB
SUB ON_STEP_sali_locanda()
    r% = TELEPORT(ACTOR(), 18, 95)
    GAMELOG("sali alle camere della locanda")
END SUB
SUB ON_STEP_scendi_locanda()
    r% = TELEPORT(ACTOR(), 3, 84)
    GAMELOG("torni nella sala della locanda")
END SUB
