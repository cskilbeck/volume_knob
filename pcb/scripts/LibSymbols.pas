{..............................................................................}
{ LibSymbols - Altium DelphiScript                                             }
{                                                                              }
{ Builds the symbols listed in <lib>-symbols.txt in the open SchLib, where    }
{ <lib> is the SchLib's name (jig.SchLib -> jig-symbols.txt, written by        }
{ scripts\make_jig_lib.py). The data file must sit next to the SchLib.         }
{                                                                              }
{ One component per value (RES_1206_47K etc.), each carrying its own hidden    }
{ Value, JLCPCB (LCSC number) and Part (MPN) parameters and a link to its      }
{ footprint in any PcbLib of the project. Comment is =Value.                   }
{                                                                              }
{ Every symbol named in the data file is emptied (pins, drawing, parameters,   }
{ footprint link) and redrawn in place, and any duplicate copies are deleted,  }
{ so edit make_jig_lib.py, re-run it, and re-run this as often as needed.      }
{ Symbols not in the data file are left alone. Placed parts keep their old     }
{ copy until Tools >> Update From Libraries.                                   }
{                                                                              }
{ Run: open the SchLib and make it the active document, then                   }
{ File >> Run Script >> LibSymbols.pas >> BuildSymbols.                         }
{ Writes <lib>-symbols.log next to the SchLib (saved after every step). Save   }
{ the SchLib afterwards.                                                       }
{..............................................................................}

Const
    DataSuffix = '-symbols.txt';
    LogSuffix  = '-symbols.log';

Var
    Lib     : ISch_Lib;
    Log     : TStringList;
    LogPath : String;
    CurPart : Integer;     // sub-part (1 = A) that new objects go into
    InPlace : Boolean;     // rebuilding a component that is already in the library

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
Function ML(S : String) : Integer;
Begin
    // micrometres in the data file -> Altium coordinates
    Result := MMsToCoord(StrToInt(S) / 1000);
End;

{..............................................................................}
Procedure Note(S : String);
Begin
    Log.Add(S);
    Log.SaveToFile(LogPath);
End;

{..............................................................................}
Function Electrical(S : String) : Integer;
Begin
    Result := eElectricPassive;
    If S = 'Input'  Then Result := eElectricInput;
    If S = 'Output' Then Result := eElectricOutput;
    If S = 'I/O'    Then Result := eElectricIO;
    If S = 'Power'  Then Result := eElectricPower;
End;

{..............................................................................}
Function Orientation(S : String) : Integer;
Begin
    Result := eRotate0;
    If S = '90'  Then Result := eRotate90;
    If S = '180' Then Result := eRotate180;
    If S = '270' Then Result := eRotate270;
End;

{..............................................................................}
Function FindComponent(Name : String) : ISch_Component;
Var
    It   : ISch_Iterator;
    Comp : ISch_Component;
Begin
    Result := Nil;
    It := Lib.SchLibIterator_Create;
    It.AddFilter_ObjectSet(MkSet(eSchComponent));
    Try
        Comp := It.FirstSchObject;
        While Comp <> Nil Do
        Begin
            If Comp.LibReference = Name Then
            Begin
                Result := Comp;
                Break;
            End;
            Comp := It.NextSchObject;
        End;
    Finally
        Lib.SchIterator_Destroy(It);
    End;
End;

{..............................................................................}
Procedure AddChild(Comp : ISch_Component; Obj : ISch_BasicContainer);
// Adds Obj to Comp. A component already in the library must be told about
// the new object, as in Altium's own examples, or the edit doesn't stick.
Begin
    Comp.AddSchObject(Obj);
    If InPlace Then
        SchServer.RobotManager.SendMessage(Comp.I_ObjectAddress, c_BroadCast,
            SCHM_PrimitiveRegistration, Obj.I_ObjectAddress);
End;

{..............................................................................}
Function CountChildren(Comp : ISch_Component) : Integer;
Var
    It  : ISch_Iterator;
    Obj : ISch_BasicContainer;
Begin
    Result := 0;
    It := Comp.SchIterator_Create;
    It.AddFilter_ObjectSet(MkSet(ePin, eRectangle, eRoundRectangle, ePolyline, ePolygon, eLine,
                                 eArc, eEllipticalArc, eEllipse, eBezier, ePie, eLabel));
    Try
        Obj := It.FirstSchObject;
        While Obj <> Nil Do
        Begin
            Inc(Result);
            Obj := It.NextSchObject;
        End;
    Finally
        Comp.SchIterator_Destroy(It);
    End;
End;

{..............................................................................}
Procedure AddParam(Comp : ISch_Component; Name, Text : String);
Var
    P : ISch_Parameter;
Begin
    If Text = '' Then Exit;
    P := SchServer.SchObjectFactory(eParameter, eCreate_Default);
    P.Name     := Name;
    P.Text     := Text;
    P.IsHidden := True;
    P.Location := Point(0, 0);
    AddChild(Comp, P);
End;

{..............................................................................}
Procedure SetupComponent(Comp : ISch_Component; F : TStringList);
// COMP name designator description footprint value lcsc part part-count
Begin
    Comp.CurrentPartID        := 1;
    Comp.DisplayMode          := 0;
    If (F.Count > 8) And (F[8] <> '') Then
        Comp.PartCount        := StrToInt(F[8])
    Else
        Comp.PartCount        := 1;
    Comp.LibReference         := F[1];
    Comp.Designator.Text      := F[2];
    Comp.Designator.IsHidden  := False;
    Comp.Comment.Text         := '=Value';
    Comp.Comment.IsHidden     := False;
    Comp.ComponentDescription := F[3];
    AddParam(Comp, 'Value', F[5]);
    If F.Count > 6 Then AddParam(Comp, 'JLCPCB', F[6]);
    If F.Count > 7 Then AddParam(Comp, 'Part', F[7]);
End;

{..............................................................................}
Procedure StripComponent(Comp : ISch_Component);
// Removes every pin, drawing object, footprint link and Value/JLCPCB/Part
// parameter from an existing component, leaving an empty shell (designator
// and comment kept) to be rebuilt in place. Clears out stacked duplicates
// left by earlier runs too.
Var
    It    : ISch_Iterator;
    Obj   : ISch_BasicContainer;
    Dead  : TInterfaceList;
    Impls : TInterfaceList;
    I     : Integer;
Begin
    Dead  := TInterfaceList.Create;
    Impls := TInterfaceList.Create;
    It := Comp.SchIterator_Create;
    It.AddFilter_ObjectSet(MkSet(ePin, eRectangle, eRoundRectangle, ePolyline, ePolygon, eLine,
                                 eArc, eEllipticalArc, eEllipse, eBezier, ePie, eLabel,
                                 eParameter, eImplementation));
    Try
        Obj := It.FirstSchObject;
        While Obj <> Nil Do
        Begin
            If Obj.ObjectId = eImplementation Then
                Impls.Add(Obj)
            Else If Obj.ObjectId = eParameter Then
            Begin
                If (Obj.Name = 'Value') Or (Obj.Name = 'JLCPCB') Or (Obj.Name = 'Part') Then
                    Dead.Add(Obj);
            End
            Else
                Dead.Add(Obj);
            Obj := It.NextSchObject;
        End;
    Finally
        Comp.SchIterator_Destroy(It);
    End;
    // Each removal must be followed by the registration message (as in
    // Altium's DeleteSchObjects example) or the object stays in the component.
    For I := 0 To Dead.Count - 1 Do
    Begin
        Obj := Dead.Items[I];
        Comp.RemoveSchObject(Obj);
        SchServer.RobotManager.SendMessage(Comp.I_ObjectAddress, c_BroadCast,
            SCHM_PrimitiveRegistration, Obj.I_ObjectAddress);
    End;
    For I := 0 To Impls.Count - 1 Do
        Comp.RemoveSchImplementation(Impls.Items[I]);
    Note('    stripped ' + IntToStr(Dead.Count) + ' objects, ' + IntToStr(Impls.Count)
         + ' footprint link(s); ' + IntToStr(CountChildren(Comp)) + ' pins/graphics left (should be 0)');
    Dead.Free;
    Impls.Free;
End;

{..............................................................................}
Procedure RemoveOtherCopies(Name : String; Keep : ISch_Component);
// Deletes any further components with the same name (left by earlier runs).
Var
    It   : ISch_Iterator;
    Comp : ISch_Component;
    Dead : TInterfaceList;
    I    : Integer;
Begin
    Dead := TInterfaceList.Create;
    It := Lib.SchLibIterator_Create;
    It.AddFilter_ObjectSet(MkSet(eSchComponent));
    Try
        Comp := It.FirstSchObject;
        While Comp <> Nil Do
        Begin
            If (Comp.LibReference = Name) And (Comp.I_ObjectAddress <> Keep.I_ObjectAddress) Then
                Dead.Add(Comp);
            Comp := It.NextSchObject;
        End;
    Finally
        Lib.SchIterator_Destroy(It);
    End;
    For I := 0 To Dead.Count - 1 Do
    Begin
        Comp := Dead.Items[I];
        Lib.RemoveSchComponent(Comp);
        SchServer.RobotManager.SendMessage(Lib.I_ObjectAddress, c_BroadCast,
            SCHM_PrimitiveRegistration, Comp.I_ObjectAddress);
    End;
    If Dead.Count > 0 Then Note('    removed ' + IntToStr(Dead.Count) + ' duplicate copies');
    Dead.Free;
End;

{..............................................................................}
Procedure AddFootprint(Comp : ISch_Component; Footprint, Descr : String);
Var
    Impl : ISch_Implementation;
Begin
    Impl := Comp.AddSchImplementation;
    Impl.ClearAllDatafileLinks;
    Impl.ModelName   := Footprint;
    Impl.ModelType   := 'PCBLIB';
    Impl.Description := Descr;
    Impl.AddDataFileLink(Footprint, '', 'PCBLIB');
    Impl.IsCurrent   := True;
End;

{..............................................................................}
Procedure Own(Obj : ISch_GraphicalObject);
Begin
    Obj.OwnerPartId          := CurPart;
    Obj.OwnerPartDisplayMode := 0;
End;

{..............................................................................}
Procedure AddRect(Comp : ISch_Component; F : TStringList);
// RECT x0 y0 x1 y1 colour fill
Var
    R : ISch_Rectangle;
Begin
    R := SchServer.SchObjectFactory(eRectangle, eCreate_Default);
    Own(R);
    R.Location  := Point(ML(F[1]), ML(F[2]));
    R.Corner    := Point(ML(F[3]), ML(F[4]));
    R.LineWidth := eSmall;
    R.Color     := StrToInt(F[5]);
    R.AreaColor := StrToInt(F[6]);
    R.IsSolid   := True;
    AddChild(Comp, R);
End;

{..............................................................................}
Procedure AddLine(Comp : ISch_Component; F : TStringList);
// LINE colour x1 y1 x2 y2 [...]
Var
    L    : ISch_Polyline;
    I, N : Integer;
Begin
    N := (F.Count - 2) Div 2;
    L := SchServer.SchObjectFactory(ePolyline, eCreate_Default);
    Own(L);
    L.LineWidth     := eSmall;
    L.Color         := StrToInt(F[1]);
    L.VerticesCount := N;
    For I := 1 To N Do
        L.Vertex[I] := Point(ML(F[2 * I]), ML(F[2 * I + 1]));
    AddChild(Comp, L);
End;

{..............................................................................}
Procedure AddPoly(Comp : ISch_Component; F : TStringList);
// POLY colour fill x1 y1 x2 y2 x3 y3 [...]
Var
    G    : ISch_Polygon;
    I, N : Integer;
Begin
    N := (F.Count - 3) Div 2;
    G := SchServer.SchObjectFactory(ePolygon, eCreate_Default);
    Own(G);
    G.LineWidth     := eSmall;
    G.Color         := StrToInt(F[1]);
    G.AreaColor     := StrToInt(F[2]);
    G.IsSolid       := True;
    G.VerticesCount := N;
    For I := 1 To N Do
        G.Vertex[I] := Point(ML(F[2 * I + 1]), ML(F[2 * I + 2]));
    AddChild(Comp, G);
End;

{..............................................................................}
Procedure AddArc(Comp : ISch_Component; F : TStringList);
// ARC xc yc r start-angle end-angle colour
Var
    A : ISch_Arc;
Begin
    A := SchServer.SchObjectFactory(eArc, eCreate_Default);
    Own(A);
    A.Location   := Point(ML(F[1]), ML(F[2]));
    A.Radius     := ML(F[3]);
    A.StartAngle := StrToInt(F[4]);
    A.EndAngle   := StrToInt(F[5]);
    A.LineWidth  := eSmall;
    A.Color      := StrToInt(F[6]);
    AddChild(Comp, A);
End;

{..............................................................................}
Procedure AddPin(Comp : ISch_Component; F : TStringList);
// PIN designator name type x y orientation length show-name show-designator
Var
    P : ISch_Pin;
Begin
    P := SchServer.SchObjectFactory(ePin, eCreate_Default);
    Own(P);
    P.Designator     := F[1];
    P.Name           := F[2];
    P.Electrical     := Electrical(F[3]);
    P.Location       := Point(ML(F[4]), ML(F[5]));
    P.Orientation    := Orientation(F[6]);
    P.PinLength      := ML(F[7]);
    P.ShowName       := F[8] = '1';
    P.ShowDesignator := F[9] = '1';
    P.Color          := 0;
    AddChild(Comp, P);
End;

{..............................................................................}
Procedure BuildSymbols;
Var
    Dir, Base, Path, Fp, FpDescr : String;
    Data, F : TStringList;
    I, Made : Integer;
    Comp, Old, Last, Scratch : ISch_Component;
    IsNew : Boolean;
Begin
    If SchServer = Nil Then Exit;
    Lib := SchServer.GetCurrentSchDocument;
    If (Lib = Nil) Or (Lib.ObjectID <> eSchLib) Then
    Begin
        ShowError('Open the SchLib and make it the active document first.');
        Exit;
    End;
    Dir  := ExtractFilePath(Lib.DocumentName);
    Base := ChangeFileExt(ExtractFileName(Lib.DocumentName), '');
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
    Note('BuildSymbols ' + DateTimeToStr(Now) + ' from ' + Path);
    Made := 0;
    Comp := Nil;
    Last := Nil;

    // Objects can't be removed from the symbol that is open in the editor, so
    // show an empty scratch symbol while working and delete it at the end.
    If Lib.CurrentSchComponent <> Nil Then
        Note('Symbol open in the editor: ' + Lib.CurrentSchComponent.LibReference);
    Scratch := SchServer.SchObjectFactory(eSchComponent, eCreate_Default);
    Scratch.CurrentPartID := 1;
    Scratch.DisplayMode   := 0;
    Scratch.LibReference  := '_LIB_SCRATCH';
    Lib.AddSchComponent(Scratch);
    SchServer.RobotManager.SendMessage(Nil, c_BroadCast, SCHM_PrimitiveRegistration, Scratch.I_ObjectAddress);
    Lib.CurrentSchComponent := Scratch;
    Note('Switched the editor to _LIB_SCRATCH');
    RemoveOtherCopies('_LIB_SCRATCH', Scratch);   // left over from a run that crashed

    SchServer.ProcessControl.PreProcess(Lib, '');
    Try
        For I := 0 To Data.Count - 1 Do
        Begin
            If (Data[I] = '') Or (Copy(Data[I], 1, 1) = '#') Then Continue;
            SplitTabs(Data[I], F);
            If F[0] = 'COMP' Then
            Begin
                Note(F[1] + ':');
                Old := FindComponent(F[1]);
                If Old <> Nil Then
                Begin
                    // Rebuild in place: empty the existing component and redraw it.
                    RemoveOtherCopies(F[1], Old);
                    StripComponent(Old);
                    Comp  := Old;
                    IsNew := False;
                    InPlace := True;
                End
                Else
                Begin
                    Comp  := SchServer.SchObjectFactory(eSchComponent, eCreate_Default);
                    IsNew := True;
                    InPlace := False;
                    Note('    new');
                End;
                CurPart := 1;
                SetupComponent(Comp, F);
                Fp      := F[4];
                FpDescr := F[3];
            End
            Else If Comp <> Nil Then
            Begin
                If F[0] = 'PART' Then CurPart := StrToInt(F[1]);
                If F[0] = 'RECT' Then AddRect(Comp, F);
                If F[0] = 'ARC'  Then AddArc(Comp, F);
                If F[0] = 'LINE' Then AddLine(Comp, F);
                If F[0] = 'POLY' Then AddPoly(Comp, F);
                If F[0] = 'PIN'  Then AddPin(Comp, F);
                If F[0] = 'END'  Then
                Begin
                    If IsNew Then
                    Begin
                        Lib.AddSchComponent(Comp);
                        SchServer.RobotManager.SendMessage(Nil, c_BroadCast,
                            SCHM_PrimitiveRegistration, Comp.I_ObjectAddress);
                        Note('    added to library');
                    End
                    Else
                        Note('    rebuilt in place: ' + IntToStr(CountChildren(Comp)) + ' pins/graphics');
                    Try
                        AddFootprint(Comp, Fp, FpDescr);
                        Note('    footprint ' + Fp);
                    Except
                        Note('    FOOTPRINT LINK FAILED (' + Fp + ') - add it by hand');
                    End;
                    Last := Comp;
                    Comp := Nil;
                    Inc(Made);
                End;
            End;
        End;
    Finally
        SchServer.ProcessControl.PostProcess(Lib, '');
    End;

    If Last <> Nil Then
    Begin
        Lib.CurrentSchComponent := Last;
        Lib.RemoveSchComponent(Scratch);
        SchServer.RobotManager.SendMessage(Lib.I_ObjectAddress, c_BroadCast,
            SCHM_PrimitiveRegistration, Scratch.I_ObjectAddress);
        Note('Removed _LIB_SCRATCH');
    End;
    Lib.GraphicallyInvalidate;
    Note(IntToStr(Made) + ' symbol(s) built');
    ShowMessage(IntToStr(Made) + ' symbol(s) built. See ' + Base + LogSuffix + '. Save the SchLib.');
    Data.Free;
    F.Free;
    Log.Free;
End;
