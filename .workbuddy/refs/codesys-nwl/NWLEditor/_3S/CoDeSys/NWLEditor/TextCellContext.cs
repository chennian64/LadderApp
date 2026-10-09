using System;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.NWLEditor;

public abstract class TextCellContext
{
	protected int _nProjectHandle;

	protected Guid _guidObject;

	protected IAdapter _adapter;

	public bool _bNoHelpButton;

	public virtual IInputAssistantCategory[] InputAssistantCategories => (IInputAssistantCategory[])(object)new IInputAssistantCategory[0];

	public virtual bool bInputAssistant => false;

	public int ProjectHandle => _nProjectHandle;

	public Guid ObjectGuid => _guidObject;

	public IAdapter Adapter => _adapter;

	public void Initialize(IAdapter adapter, int nProjectHandle, Guid guidObject)
	{
		_adapter = adapter;
		_nProjectHandle = nProjectHandle;
		_guidObject = guidObject;
	}
}
