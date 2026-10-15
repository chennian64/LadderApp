using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{FFF1E223-4C07-403a-8F65-EE9035C0AD4D}")]
[StorageVersion("3.3.0.0")]
public class CFCReturnText : AbstractCFCText
{
	public override bool Modifiable
	{
		get
		{
			return false;
		}
		set
		{
		}
	}

	public override string Text
	{
		get
		{
			return "RETURN";
		}
		set
		{
		}
	}

	public override IInputAssistantCategory[] InputAssistantCategories => null;
}
