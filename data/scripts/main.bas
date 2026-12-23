REM punto d'ingresso: gli altri file si includono con INCLUDE
INCLUDE "casa.bas"
INCLUDE "mondo.bas"

SUB ON_ACTION_cassa()
    GAMELOG("cassa aperta")
    GIVE("ingot_copper", 10)
    GIVE("strips", 10)
    GIVE("leather", 8)
END SUB
