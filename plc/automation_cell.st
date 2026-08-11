(* OpenPLC-ready IEC 61131-3 Structured Text source.
   The logic is organized as ladder-style networks so it can be recreated as LD
   in the OpenPLC/Beremiz editor using the same tags and Modbus map. *)

PROGRAM AutomationCell
VAR
    EntrySensor AT %IX0.0 : BOOL;
    StationSensor AT %IX0.1 : BOOL;
    ClampOpen AT %IX0.2 : BOOL;
    ClampClosed AT %IX0.3 : BOOL;
    ProcessComplete AT %IX0.4 : BOOL;
    InspectionComplete AT %IX0.5 : BOOL;
    InspectionPass AT %IX0.6 : BOOL;
    ExitSensor AT %IX0.7 : BOOL;
    GuardClosed AT %IX1.0 : BOOL;
    EStopOK AT %IX1.1 : BOOL;
    RejectBinFull AT %IX1.2 : BOOL;
    PartPresent AT %IX1.3 : BOOL;
    JamDetected AT %IX1.4 : BOOL;

    ConveyorMotor AT %QX0.0 : BOOL;
    ClampExtend AT %QX0.1 : BOOL;
    ClampRetract AT %QX0.2 : BOOL;
    ProcessStart AT %QX0.3 : BOOL;
    InspectionTrigger AT %QX0.4 : BOOL;
    RejectActuator AT %QX0.5 : BOOL;
    GreenStackLight AT %QX0.6 : BOOL;
    YellowStackLight AT %QX0.7 : BOOL;
    RedStackLight AT %QX1.0 : BOOL;

    StartCommand AT %MX0.0 : BOOL;
    StopCommand AT %MX0.1 : BOOL;
    ResetCommand AT %MX0.2 : BOOL;
    FaultAck AT %MX0.3 : BOOL;
    AutoMode AT %MX0.4 : BOOL;
    ManualMode AT %MX0.5 : BOOL;
    ManualConveyorJog AT %MX0.6 : BOOL;
    ManualClampExtend AT %MX0.7 : BOOL;
    ManualClampRetract AT %MX1.0 : BOOL;
    ManualProcess AT %MX1.1 : BOOL;
    ManualReject AT %MX1.2 : BOOL;

    RunLatch : BOOL;
    MachinePermissive : BOOL;
    FaultLatched : BOOL;
    FaultAcknowledged : BOOL;
    ActiveFaultCode AT %MW10 : INT;
    ActiveFaultSeverity AT %MW11 : INT;
    SequenceState AT %MW12 : INT;

    T_Index : TON;
    T_ClampClose : TON;
    T_Process : TON;
    T_Inspection : TON;
    T_Release : TON;
    T_Reject : TON;
END_VAR

(* NETWORK 1 - Master Control *)
IF StopCommand OR FaultLatched THEN
    RunLatch := FALSE;
ELSIF StartCommand AND AutoMode AND MachinePermissive THEN
    RunLatch := TRUE;
END_IF;

(* NETWORK 2 - Safety Permissives *)
MachinePermissive := EStopOK AND GuardClosed AND NOT RejectBinFull AND NOT FaultLatched;

(* NETWORK 9 / 10 - Fault Detection and Alarm Latching *)
IF NOT EStopOK THEN
    FaultLatched := TRUE; ActiveFaultCode := 1; ActiveFaultSeverity := 3;
ELSIF RunLatch AND NOT GuardClosed THEN
    FaultLatched := TRUE; ActiveFaultCode := 2; ActiveFaultSeverity := 3;
ELSIF ClampOpen AND ClampClosed THEN
    FaultLatched := TRUE; ActiveFaultCode := 9; ActiveFaultSeverity := 2;
ELSIF RejectBinFull THEN
    FaultLatched := TRUE; ActiveFaultCode := 10; ActiveFaultSeverity := 1;
ELSIF JamDetected THEN
    FaultLatched := TRUE; ActiveFaultCode := 11; ActiveFaultSeverity := 2;
END_IF;

IF FaultAck THEN
    FaultAcknowledged := TRUE;
END_IF;

IF ResetCommand AND FaultAcknowledged AND EStopOK AND GuardClosed THEN
    FaultLatched := FALSE;
    FaultAcknowledged := FALSE;
    ActiveFaultCode := 0;
    ActiveFaultSeverity := 0;
    SequenceState := 0;
END_IF;

(* NETWORK 3-8 - Automatic Sequence *)
ConveyorMotor := FALSE;
ClampExtend := FALSE;
ClampRetract := FALSE;
ProcessStart := FALSE;
InspectionTrigger := FALSE;
RejectActuator := FALSE;

IF FaultLatched THEN
    SequenceState := 90;
ELSIF ManualMode THEN
    SequenceState := 0;
    ConveyorMotor := ManualConveyorJog AND MachinePermissive AND NOT ClampClosed;
    ClampExtend := ManualClampExtend AND MachinePermissive AND NOT ClampClosed;
    ClampRetract := ManualClampRetract AND MachinePermissive AND NOT ClampOpen;
    ProcessStart := ManualProcess AND MachinePermissive AND StationSensor AND ClampClosed;
    RejectActuator := ManualReject AND MachinePermissive AND NOT RejectBinFull;
ELSIF AutoMode AND RunLatch THEN
    CASE SequenceState OF
        0: SequenceState := 10;
        10:
            IF EntrySensor AND PartPresent THEN SequenceState := 20; END_IF;
        20:
            ConveyorMotor := MachinePermissive AND NOT ClampClosed;
            T_Index(IN := NOT StationSensor, PT := T#2s);
            IF T_Index.Q THEN FaultLatched := TRUE; ActiveFaultCode := 3; ActiveFaultSeverity := 2; END_IF;
            IF StationSensor THEN SequenceState := 30; END_IF;
        30:
            ClampExtend := MachinePermissive AND NOT ClampClosed;
            T_ClampClose(IN := NOT ClampClosed, PT := T#2s);
            IF T_ClampClose.Q THEN FaultLatched := TRUE; ActiveFaultCode := 4; ActiveFaultSeverity := 2; END_IF;
            IF ClampClosed THEN SequenceState := 40; END_IF;
        40:
            ProcessStart := MachinePermissive AND StationSensor AND ClampClosed;
            T_Process(IN := NOT ProcessComplete, PT := T#4s);
            IF T_Process.Q THEN FaultLatched := TRUE; ActiveFaultCode := 6; ActiveFaultSeverity := 2; END_IF;
            IF ProcessComplete THEN SequenceState := 50; END_IF;
        50:
            InspectionTrigger := MachinePermissive;
            T_Inspection(IN := NOT InspectionComplete, PT := T#1500ms);
            IF T_Inspection.Q THEN FaultLatched := TRUE; ActiveFaultCode := 7; ActiveFaultSeverity := 2; END_IF;
            IF InspectionComplete AND InspectionPass THEN SequenceState := 60; END_IF;
            IF InspectionComplete AND NOT InspectionPass THEN SequenceState := 70; END_IF;
        70:
            RejectActuator := MachinePermissive AND NOT RejectBinFull;
            T_Reject(IN := TRUE, PT := T#400ms);
            IF T_Reject.Q THEN SequenceState := 60; END_IF;
        60:
            ClampRetract := MachinePermissive AND NOT ClampOpen;
            ConveyorMotor := MachinePermissive AND ClampOpen AND NOT ClampClosed;
            T_Release(IN := NOT ExitSensor, PT := T#4500ms);
            IF T_Release.Q THEN FaultLatched := TRUE; ActiveFaultCode := 8; ActiveFaultSeverity := 2; END_IF;
            IF ExitSensor THEN SequenceState := 10; END_IF;
    ELSE
        SequenceState := 0;
    END_CASE;
ELSE
    SequenceState := 0;
END_IF;

(* NETWORK 12 - Stack Light *)
GreenStackLight := RunLatch AND NOT FaultLatched;
YellowStackLight := NOT RunLatch AND NOT FaultLatched;
RedStackLight := FaultLatched;

END_PROGRAM
