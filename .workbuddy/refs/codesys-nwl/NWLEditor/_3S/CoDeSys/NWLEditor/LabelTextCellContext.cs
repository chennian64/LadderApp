using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.NWLEditor;

public class LabelTextCellContext : TextCellContext
{
	public override IInputAssistantCategory[] InputAssistantCategories => (IInputAssistantCategory[])(object)new IInputAssistantCategory[1] { (IInputAssistantCategory)APEnvironment.CreateLabelsInputAssistantCategory() };

	public override bool bInputAssistant => true;
}
