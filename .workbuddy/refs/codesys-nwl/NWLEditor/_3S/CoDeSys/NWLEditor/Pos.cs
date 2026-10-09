using System;

namespace _3S.CoDeSys.NWLEditor;

[Flags]
public enum Pos
{
	None = 0,
	Left = 1,
	Right = 2,
	Up = 4,
	Down = 8,
	Begin = 0x10,
	End = 0x20,
	Inside = 0x40
}
