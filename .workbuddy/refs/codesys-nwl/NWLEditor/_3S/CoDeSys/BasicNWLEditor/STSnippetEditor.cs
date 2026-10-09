using System;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.IECTextEditor;
using _3S.CoDeSys.ImplementationObject;
using _3S.CoDeSys.NWLEditor;
using _3S.CoDeSys.STObject;

namespace _3S.CoDeSys.BasicNWLEditor;

internal class STSnippetEditor : IEditor
{
	private IIECTextEditor _textEditor;

	private IActionObject2 _actionObject;

	private ISTImplementationObject _stImplObject;

	private IMetaObject _metaObject;

	private Guid _guidObject;

	public IActionObject2 ActionObject => _actionObject;

	public ISTImplementationObject Implementation => _stImplObject;

	public Guid ObjectGuid => _guidObject;

	public int ProjectHandle => ((IEngine)APEnvironment.Engine).Projects.PrimaryProject.Handle;

	public STSnippetEditor(Guid objectguid, ISTImplementationObject implObj, IUniqueIdGenerator idGenerator)
	{
		if (implObj == null)
		{
			throw new ArgumentNullException("implObj");
		}
		_actionObject = APEnvironment.CreateActionObject();
		_metaObject = APEnvironment.CreateMetaObject();
		_stImplObject = implObj;
		_actionObject.SetImplementation((IImplementationObject)(object)_stImplObject);
		_stImplObject.TextDocument.SetUniqueIdGenerator(idGenerator);
		_metaObject = (IMetaObject)(object)new STSnippetMetaObject((IObject)(object)_actionObject, objectguid);
		_guidObject = objectguid;
	}

	internal void UpdateImplementation(ISTImplementationObject implObj)
	{
		_stImplObject = implObj;
		_actionObject.SetImplementation((IImplementationObject)(object)_stImplObject);
	}

	public void Initialize(IIECTextEditor textEditor)
	{
		if (textEditor == null)
		{
			throw new ArgumentNullException("textEditor");
		}
		_textEditor = textEditor;
	}

	public IMetaObject GetObjectToRead()
	{
		return _metaObject;
	}

	public void Reload()
	{
	}

	public void SetObject(int nProjectHandle, Guid objectGuid)
	{
	}

	public void Save(bool bCommit)
	{
	}

	public IMetaObject GetObjectToModify()
	{
		return _metaObject;
	}
}
