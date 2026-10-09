using System;

namespace _3S.CoDeSys.SFCEditor;

[Flags]
public enum Pos
{
	None = 0,
	StepEntry = 1,
	StepExit = 2,
	StepActive = 4,
	StepEmptyActionBlock = 8,
	ActionBlockBefore = 0x10,
	ActionBlockAfter = 0x20,
	ActionAssociationBefore = 0x40,
	BranchLeft = 0x80,
	BranchRight = 0x100,
	BeforeElement = 0x200,
	AfterElement = 0x400
}
