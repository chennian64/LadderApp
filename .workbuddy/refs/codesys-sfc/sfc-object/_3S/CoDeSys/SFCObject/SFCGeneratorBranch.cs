using System;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

internal class SFCGeneratorBranch : SFCGeneratorContainer
{
	private bool _bAlternative;

	public SFCGeneratorBranch(bool bAlternative)
	{
		_bAlternative = bAlternative;
	}

	public override void Add(SFCGeneratorElement element)
	{
		if (!typeof(SFCGeneratorSegment).IsAssignableFrom(element.GetType()))
		{
			throw new InvalidOperationException("Only segments can be added to a branch");
		}
		base.Add(element);
	}

	public override int Generate(LStringBuilder sb, bool bAlternative)
	{
		int num = 0;
		foreach (SFCGeneratorSegment element in _elements)
		{
			num += element.Generate(sb, _bAlternative);
		}
		if ((!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)5, (ushort)0) || APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)0, (ushort)0)) && !APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)2, (ushort)0))
		{
			bAlternative = false;
		}
		if (_bAlternative && !bAlternative)
		{
			for (int i = 0; i < num; i++)
			{
				sb.Append("END_IF\r\n");
			}
			num = 0;
		}
		return num;
	}
}
