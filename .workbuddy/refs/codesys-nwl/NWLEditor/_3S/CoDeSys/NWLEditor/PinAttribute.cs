using System;

namespace _3S.CoDeSys.NWLEditor;

[Flags]
public enum PinAttribute : short
{
	None = 0,
	MainOutput = 1,
	En = 2,
	Eno = 4
}
