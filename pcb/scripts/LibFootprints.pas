{..............................................................................}
{ LibFootprints - Altium DelphiScript                                          }
{                                                                              }
{ Builds the footprints listed in <lib>-footprints.txt in the open PcbLib,    }
{ where <lib> is the PcbLib's name (jig.PcbLib -> jig-footprints.txt, written  }
{ by scripts\make_jig_lib.py). The data file must sit next to the PcbLib;      }
{ STEP models are read from the 3D (or else Models) folder next to it.         }
{                                                                              }
{ Every footprint named in the data file is DELETED and RECREATED, 3D body     }
{ included, so edit make_jig_lib.py, re-run it, and re-run this as often as    }
{ needed. Footprints not in the data file are left alone.                      }
{                                                                              }
{ Layers: SMD pads Top, through-hole pads Multi-Layer, silkscreen Top Overlay, }
{ assembly outline Mechanical 13, courtyard Mechanical 15, 3D body Mech 13.    }
{                                                                              }
{ Run: open the PcbLib and make it the active document, then                   }
{ File >> Run Script >> LibFootprints.pas >> BuildFootprints.                   }
{ Writes <lib>-footprints.log next to the PcbLib (saved after every step, so   }
{ after a crash its last line shows where it stopped). Save the PcbLib after.  }
{..............................................................................}

Const
    DataSuffix    = '-footprints.txt';
    LogSuffix     = '-footprints.log';
    RectCornerPct = 15;     // corner radius of 'R' pads, % of the shorter side

Var
    Lib     : IPCB_Library;
    Log     : TStringList;
    LogPath : String;
    Dir     : String;

{..............................................................................}
Procedure SplitTabs(S : String; Fields : TStringList);
Var
    P : Integer;
Begin
    Fields.Clear;
    P := Pos(#9, S);
    While P > 0 Do
    Begin
        Fields.Add(Copy(S, 1, P - 1));
        S := Copy(S, P + 1, Length(S));
        P := Pos(#9, S);
    End;
    Fields.Add(S);
End;

{..............................................................................}
Function UM(S : String) : Integer;
Begin
    // micrometres -> Altium coordinates. Footprint coordinates in a PcbLib are
    // relative to the footprint origin: never add Board.XOrigin / YOrigin.
    Result := MMsToCoord(StrToInt(S) / 1000);
End;

{..............................................................................}
Procedure Note(S : String);
Begin
    Log.Add(S);
    Log.SaveToFile(LogPath);
End;

{..............................................................................}
Function LayerOf(S : String) : Integer;
Begin
    Result := eTopOverlay;
    If S = 'ASSY'  Then Result := eMechanical13;
    If S = 'CRTYD' Then Result := eMechanical15;
End;

{..............................................................................}
Procedure AddObj(Comp : IPCB_LibComponent; Obj : IPCB_Primitive);
Begin
    Comp.AddPCBObject(Obj);
    PCBServer.SendMessageToRobots(Comp.I_ObjectAddress, c_Broadcast,
        PCBM_BoardRegisteration, Obj.I_ObjectAddress);
End;

{..............................................................................}
Procedure AddPad(Comp : IPCB_LibComponent; F : TStringList);
// PAD name x y w h shape hole plated [slot]
Var
    Pad  : IPCB_Pad;
    Hole : Integer;
Begin
    Pad := PCBServer.PCBObjectFactory(ePadObject, eNoDimension, eCreate_Default);
    Pad.Mode     := ePadMode_Simple;
    Pad.Name     := F[1];
    Pad.X        := UM(F[2]);
    Pad.Y        := UM(F[3]);
    Pad.TopXSize := UM(F[4]);
    Pad.TopYSize := UM(F[5]);
    Hole := UM(F[7]);
    If Hole > 0 Then
    Begin
        Pad.Layer    := eMultiLayer;
        Pad.HoleSize := Hole;
        Pad.Plated   := F[8] = '1';
        Pad.MidXSize := Pad.TopXSize;
        Pad.MidYSize := Pad.TopYSize;
        Pad.BotXSize := Pad.TopXSize;
        Pad.BotYSize := Pad.TopYSize;
    End
    Else
    Begin
        Pad.Layer    := eTopLayer;
        Pad.HoleSize := 0;
    End;

    If (F[6] = 'C') Or (F[6] = 'O') Then
        Pad.TopShape := eRounded           // round when w = h, obround otherwise
    Else If F[6] = 'S' Then
        Pad.TopShape := eRectangular
    Else
    Begin
        Pad.TopShape := eRoundedRectangular;
        Pad.SetState_StackCRPctOnLayer(eTopLayer, RectCornerPct);
    End;
    If Hole > 0 Then
    Begin
        Pad.MidShape := Pad.TopShape;
        Pad.BotShape := Pad.TopShape;
        // optional slot: F[9] = slot length, along the pad's long axis
        If F.Count > 9 Then
            If UM(F[9]) > 0 Then
            Begin
                Pad.HoleType  := eSlotHole;
                Pad.HoleWidth := UM(F[9]);
                If Pad.TopYSize > Pad.TopXSize Then
                    Pad.HoleRotation := 90
                Else
                    Pad.HoleRotation := 0;
            End;
        If F[6] = 'R' Then
        Begin
            Pad.SetState_StackCRPctOnLayer(eMidLayer1, RectCornerPct);
            Pad.SetState_StackCRPctOnLayer(eBottomLayer, RectCornerPct);
        End;
    End;
    AddObj(Comp, Pad);
End;

{..............................................................................}
Procedure AddLine(Comp : IPCB_LibComponent; F : TStringList);
// LINE layer x1 y1 x2 y2 width
Var
    T : IPCB_Track;
Begin
    T := PCBServer.PCBObjectFactory(eTrackObject, eNoDimension, eCreate_Default);
    T.Layer := LayerOf(F[1]);
    T.X1 := UM(F[2]);
    T.Y1 := UM(F[3]);
    T.X2 := UM(F[4]);
    T.Y2 := UM(F[5]);
    T.Width := UM(F[6]);
    AddObj(Comp, T);
End;

{..............................................................................}
Procedure AddArc(Comp : IPCB_LibComponent; F : TStringList);
// ARC layer xc yc r width a0 a1
Var
    A : IPCB_Arc;
Begin
    A := PCBServer.PCBObjectFactory(eArcObject, eNoDimension, eCreate_Default);
    A.Layer      := LayerOf(F[1]);
    A.XCenter    := UM(F[2]);
    A.YCenter    := UM(F[3]);
    A.Radius     := UM(F[4]);
    A.LineWidth  := UM(F[5]);
    A.StartAngle := StrToInt(F[6]);
    A.EndAngle   := StrToInt(F[7]);
    AddObj(Comp, A);
End;

{..............................................................................}
Procedure AddStep(Comp : IPCB_LibComponent; F : TStringList);
// STEP file rotz dz
Var
    B    : IPCB_ComponentBody;
    M    : IPCB_Model;
    Path : String;
Begin
    Path := Dir + '3D\' + F[1];
    If Not FileExists(Path) Then Path := Dir + 'Models\' + F[1];
    If Not FileExists(Path) Then
    Begin
        Note('    STEP NOT FOUND in 3D\ or Models\: ' + F[1]);
        Exit;
    End;
    Try
        B := PCBServer.PCBObjectFactory(eComponentBodyObject, eNoDimension, eCreate_Default);
        M := B.ModelFactory_FromFilename(Path, False);
        If M = Nil Then
        Begin
            Note('    STEP could not be loaded: ' + Path);
            Exit;
        End;
        If (F[2] <> '0') Or (F[3] <> '0') Then
        Begin
            Note('    STEP rotate ' + F[2] + ' deg, lift ' + F[3] + ' um');
            M.SetState(0, 0, StrToInt(F[2]), UM(F[3]));
        End;
        B.Model := M;
        B.SetState_FromModel;
        B.Layer := eMechanical13;
        AddObj(Comp, B);
        Note('    STEP ' + F[1]);
    Except
        Note('    STEP FAILED for ' + F[1] + ' - place it by hand (Place >> 3D Body)');
    End;
End;

{..............................................................................}
Procedure BuildFootprints;
Var
    Data, F   : TStringList;
    Path      : String;
    Base      : String;
    I, Made   : Integer;
    Comp, Old : IPCB_LibComponent;
Begin
    Lib := PCBServer.GetCurrentPCBLibrary;
    If Lib = Nil Then
    Begin
        ShowError('Open the PcbLib and make it the active document first.');
        Exit;
    End;
    Dir  := ExtractFilePath(Lib.Board.FileName);
    Base := ChangeFileExt(ExtractFileName(Lib.Board.FileName), '');
    Path := Dir + Base + DataSuffix;
    If Not FileExists(Path) Then
    Begin
        ShowError('Not found: ' + Path + #13#10 + 'Run the python script that writes it first.');
        Exit;
    End;

    Data := TStringList.Create;
    F    := TStringList.Create;
    Log  := TStringList.Create;
    LogPath := Dir + Base + LogSuffix;
    Data.LoadFromFile(Path);
    Note('BuildFootprints ' + DateTimeToStr(Now) + ' from ' + Path);
    Made := 0;
    Comp := Nil;

    For I := 0 To Data.Count - 1 Do
    Begin
        If (Data[I] = '') Or (Copy(Data[I], 1, 1) = '#') Then Continue;
        SplitTabs(Data[I], F);
        If F[0] = 'FP' Then
        Begin
            Note(F[1] + ':');
            Old := Lib.GetComponentByName(F[1]);
            If Old <> Nil Then
            Begin
                Note('    removing old copy');
                Lib.RemoveComponent(Old);
            End;
            Comp := PCBServer.CreatePCBLibComp;
            Comp.Name := F[1];
            Lib.RegisterComponent(Comp);
            Comp.Height      := UM(F[2]);
            Comp.Description := F[3];
            PCBServer.PreProcess;
            Note('    created');
            Inc(Made);
        End
        Else If Comp <> Nil Then
        Begin
            If F[0] = 'PAD'  Then Begin Note('    pad '  + F[1]); AddPad(Comp, F);  End;
            If F[0] = 'LINE' Then AddLine(Comp, F);
            If F[0] = 'ARC'  Then AddArc(Comp, F);
            If F[0] = 'STEP' Then AddStep(Comp, F);
            If F[0] = 'END'  Then
            Begin
                PCBServer.PostProcess;
                Lib.CurrentComponent := Comp;
                Comp := Nil;
                Note('    done');
            End;
        End;
    End;
    If Comp <> Nil Then PCBServer.PostProcess;

    Lib.Board.ViewManager_FullUpdate;
    Note(IntToStr(Made) + ' footprint(s) built');
    ShowMessage(IntToStr(Made) + ' footprint(s) built. See ' + Base + LogSuffix + '. Save the PcbLib.');
    Data.Free;
    F.Free;
    Log.Free;
End;
