using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.NWLEditor;

public class ILOperatorTextCellContext : TextCellContext
{
	public override IInputAssistantCategory[] InputAssistantCategories
	{
		get
		{
			IInputAssistantCategory[] obj = new IInputAssistantCategory[2]
			{
				(IInputAssistantCategory)APEnvironment.CreateILImplementationKeywordsInputAssistantCategory(),
				default(IInputAssistantCategory)
			};
			IPOUsInputAssistantCategory val = APEnvironment.CreatePOUsInputAssistantCategory();
			((IInputAssistantCategory2)val).SetFlag((CategoryFlags)32, false);
			obj[1] = (IInputAssistantCategory)val;
			return (IInputAssistantCategory[])(object)obj;
		}
	}

	public override bool bInputAssistant => true;
}
