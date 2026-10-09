using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

internal class SFCGeneratorSegment : SFCGeneratorContainer
{
	public override int Generate(LStringBuilder sb, bool bAlternative)
	{
		int num = 0;
		foreach (SFCGeneratorElement element in _elements)
		{
			num += element.Generate(sb, bAlternative);
			bAlternative = false;
		}
		return num;
	}
}
