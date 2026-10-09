using System;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

internal abstract class AbstractAction : IUndoableAction
{
	protected NWLEditor Editor { get; }

	protected int IndexNW { get; }

	protected bool ILValid { get; }

	protected bool FBDValid { get; }

	protected IAdapter Adapter { get; }

	public abstract string Description { get; }

	public AbstractAction(NWLEditor editor, int iIndexNW)
	{
		if (editor == null)
		{
			throw new ArgumentNullException("editor");
		}
		Editor = editor;
		IndexNW = iIndexNW;
		Adapter = editor.Adapter;
		INWLImplementationObject implementationObject = editor.GetImplementationObject(bToModify: false);
		if (implementationObject != null && iIndexNW > -1)
		{
			INetwork network = implementationObject.GetNetwork(iIndexNW);
			INetworkWithIL val = (INetworkWithIL)(object)((network is INetworkWithIL) ? network : null);
			if (val != null)
			{
				ILValid = val.ILValid;
				FBDValid = val.FBDValid;
			}
		}
	}

	public INWLImplementationObject GetModifiableImplObj()
	{
		return Editor.GetImplementationObject(bToModify: true);
	}

	public bool Merge(IUndoableAction action)
	{
		return false;
	}

	public abstract object Undo();

	public abstract object Redo();

	public abstract void InvalidateLanguage(INetworkWithIL inwil);
}
