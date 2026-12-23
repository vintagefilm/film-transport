' Launch the Open Film Scanner PC host with no console window.
' Run Setup-ScannerPC.ps1 once so .venv exists beside this script.
Option Explicit

Dim fso, shell, root, pythonw
Set fso = CreateObject("Scripting.FileSystemObject")
Set shell = CreateObject("WScript.Shell")

root = fso.GetParentFolderName(WScript.ScriptFullName)
pythonw = root & "\.venv\Scripts\pythonw.exe"

If Not fso.FileExists(pythonw) Then
    MsgBox "Python virtual environment not found:" & vbCrLf & vbCrLf & _
        pythonw & vbCrLf & vbCrLf & _
        "Run Setup-ScannerPC.ps1 in this folder first.", _
        vbCritical, "Open Film Scanner"
    WScript.Quit 1
End If

shell.CurrentDirectory = root
' 0 = hidden window. pythonw.exe already has no console; this keeps it that way.
shell.Run """" & pythonw & """ -m scanner_pc", 0, False
