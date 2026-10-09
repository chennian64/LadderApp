using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.NWLEditor;

public class ILOperandTextCellContext : TextCellContext
{
	public override IInputAssistantCategory[] InputAssistantCategories => (IInputAssistantCategory[])(object)new IInputAssistantCategory[3]
	{
		(IInputAssistantCategory)APEnvironment.CreateVariablesInputAssistantCategory(),
		(IInputAssistantCategory)APEnvironment.CreatePOUsInputAssistantCategory(),
		(IInputAssistantCategory)APEnvironment.CreateInstanceCallsInputAssistantCategory()
	};

	public override bool bInputAssistant => true;
}
