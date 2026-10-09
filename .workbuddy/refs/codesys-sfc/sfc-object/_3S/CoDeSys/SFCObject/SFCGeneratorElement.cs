using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

internal abstract class SFCGeneratorElement
{
	public abstract int Generate(LStringBuilder sb, bool bAlternative);
}
