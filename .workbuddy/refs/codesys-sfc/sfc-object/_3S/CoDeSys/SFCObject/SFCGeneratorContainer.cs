using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

internal abstract class SFCGeneratorContainer : SFCGeneratorElement
{
	protected LList<SFCGeneratorElement> _elements = new LList<SFCGeneratorElement>();

	public virtual void Add(SFCGeneratorElement element)
	{
		_elements.Add(element);
	}
}
