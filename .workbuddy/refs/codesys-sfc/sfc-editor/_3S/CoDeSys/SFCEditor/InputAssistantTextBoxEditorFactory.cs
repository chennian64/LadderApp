using System;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.PropertyView;

namespace _3S.CoDeSys.SFCEditor;

public class InputAssistantTextBoxEditorFactory : IPropertyViewEditorFactory
{
	private InputAssistantTextBoxTreeTableViewEditor _editor;

	public InputAssistantTextBoxEditorFactory(IInputAssistantCategory[] categories, bool bReadOnly, int nProjectHandle, Guid owningObjectGuid)
	{
		_editor = new InputAssistantTextBoxTreeTableViewEditor(categories, bReadOnly, nProjectHandle, owningObjectGuid);
	}

	public IPropertyViewEditor CreatePropertyViewEditor(Guid guid)
	{
		return (IPropertyViewEditor)(object)_editor;
	}
}
