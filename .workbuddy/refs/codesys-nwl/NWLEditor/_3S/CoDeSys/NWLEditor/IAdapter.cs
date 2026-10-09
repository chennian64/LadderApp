namespace _3S.CoDeSys.NWLEditor;

public interface IAdapter : IAdapterSafetyObjectType, IAdapterObjectUpdateEvents, IAdapterInputAssistant, IAdapterColors, IAdapterSafetyOperand, IAdapterAutodeclare, IAdapterUpdate, IAdapterExceptions, IAdapterDebugBehavior, IAdapterAppearance, IAdapterOnlineHelp, IAdapterStandardCommands, IAdapterEditBehavior, IAdapterClipboardFormat, IAdapterMonitoring, IAdapterVisibility, IAdapterSafetyChange, IAdapterEditorState, IAdapterCommands, IAdapterSTSnippets, IAdapterUpdateSpecificBehavior, IAdapterPaint, IAdapterVanguard, IAdapterLocalization
{
	void Initialize(NWLEditor editor, object pouEditor, object implObjProvider);

	object GetImplementationObject(bool bToModify);

	object CreateNWLImplementationObject();

	void Save(bool bCommit);
}
