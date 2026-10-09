using _3S.CoDeSys.ToolBox;

namespace _3S.CoDeSys.NWLEditor;

public interface IAdapterToolBox
{
	IToolBoxItem[] GetToolBoxItems(NWLEditor editor);

	bool MaybeExecuteStandardSpecificCommand(NWLEditor editor, object oToolboxItem, string stPos);
}
