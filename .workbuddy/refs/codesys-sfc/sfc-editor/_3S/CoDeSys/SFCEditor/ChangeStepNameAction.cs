using System;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

internal class ChangeStepNameAction : ChangeAttributeAction
{
	private int _nProjectHandle;

	private Guid _guidReferencedActionObject;

	private string _stActionNameOriginal;

	private string _stActionNameProposed;

	public override string Description => string.Empty;

	public ChangeStepNameAction(SFCEditor editor, long idAttribute, IMetaObjectStub mosReferencedActionObject, string stProposedBaseName, bool bSelection)
		: base(editor, idAttribute, stProposedBaseName, bSelection, bSuppressFirstSelectionOnly: false)
	{
		_nProjectHandle = mosReferencedActionObject.ProjectHandle;
		_guidReferencedActionObject = mosReferencedActionObject.ObjectGuid;
		_stActionNameOriginal = mosReferencedActionObject.Name;
		_stActionNameProposed = stProposedBaseName;
	}

	public override LList<long> Redo(bool bUpdate)
	{
		base.Redo(bUpdate);
		APEnvironment.ObjectMgr.RenameObject(_nProjectHandle, _guidReferencedActionObject, _stActionNameProposed);
		return null;
	}

	public override LList<long> Undo(bool bUpdate)
	{
		base.Undo(bUpdate);
		APEnvironment.ObjectMgr.RenameObject(_nProjectHandle, _guidReferencedActionObject, _stActionNameOriginal);
		return null;
	}
}
