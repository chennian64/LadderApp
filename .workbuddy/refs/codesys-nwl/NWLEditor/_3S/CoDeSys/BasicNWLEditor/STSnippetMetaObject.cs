using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.NWLEditor;

namespace _3S.CoDeSys.BasicNWLEditor;

[TypeGuid("{7658C627-326B-4A20-8F91-1D03CD913223}")]
[StorageVersion("3.5.6.0")]
internal class STSnippetMetaObject : GenericObject2, IMetaObject, IGenericObject, IArchivable, ICloneable, IComparable
{
	private IObject _obj;

	private Guid _objectGuid;

	public Guid ObjectGuid => _objectGuid;

	public int ProjectHandle => ((IEngine)APEnvironment.Engine).Projects.PrimaryProject.Handle;

	public IObject Object => _obj;

	public string Name => string.Empty;

	public Guid Namespace => Guid.Empty;

	public Guid[] SubObjectGuids
	{
		get
		{
			throw new Exception("The method or operation is not implemented.");
		}
	}

	public bool OrderedSubObjects
	{
		get
		{
			throw new Exception("The method or operation is not implemented.");
		}
	}

	public int Index => 0;

	public Guid ParentObjectGuid => Guid.Empty;

	public bool IsToModify => true;

	public IObjectProperty[] Properties
	{
		get
		{
			throw new Exception("The method or operation is not implemented.");
		}
	}

	public STSnippetMetaObject()
	{
	}

	public STSnippetMetaObject(IObject obj, Guid objectGuid)
	{
		_obj = obj;
		_objectGuid = objectGuid;
	}

	public IObjectProperty GetProperty(Guid propertyGuid)
	{
		throw new Exception("The method or operation is not implemented.");
	}

	public void AddProperty(IObjectProperty property)
	{
		throw new Exception("The method or operation is not implemented.");
	}

	public void RemoveProperty(Guid propertyGuid)
	{
		throw new Exception("The method or operation is not implemented.");
	}
}
