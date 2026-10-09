using System;

namespace _3S.CoDeSys.NWLEditor;

[Flags]
public enum Accepts
{
	None = 0,
	Operand = 1,
	Contact = 2,
	Box = 4,
	Assign = 8,
	Jump = 0x10,
	Return = 0x20,
	Branch = 0x40,
	Coil = 0x80,
	BranchStart = 0x100,
	BranchEnd = 0x200
}
