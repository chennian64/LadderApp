using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{D851789D-AF2C-4990-9D48-A7BDC9181773}")]
[StorageVersion("3.3.0.0")]
public class SFCAttributeDescription : AbstractAttribute, ISFCAttributeDescription3, ISFCAttributeDescription2, ISFCAttributeDescription, IGenericObject, IArchivable, ICloneable, IComparable
{
	[DefaultSerialization("ReadOnly")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected bool _bReadOnly;

	[DefaultSerialization("Hidden")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected bool _bHidden;

	[DefaultSerialization("EditorVisibility")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected bool _bEditorVisibility = true;

	[DefaultSerialization("MultiLineEdit")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected bool _bMultiLineEdit;

	public override string StringIdPrefix => SFCAttributeFactory.TOKEN_ATTRIBUTE;

	public bool ReadOnly
	{
		get
		{
			CheckFactory();
			return _bReadOnly;
		}
		set
		{
			CheckReadOnly();
			_bReadOnly = value;
		}
	}

	public bool Hidden
	{
		get
		{
			CheckFactory();
			return _bHidden;
		}
		set
		{
			CheckReadOnly();
			_bHidden = value;
		}
	}

	public bool EditorVisibilityHint
	{
		get
		{
			CheckFactory();
			return _bEditorVisibility;
		}
		set
		{
			CheckReadOnly();
			_bEditorVisibility = value;
		}
	}

	public bool MultiLineEdit
	{
		get
		{
			CheckFactory();
			return _bMultiLineEdit;
		}
		set
		{
			CheckReadOnly();
			_bMultiLineEdit = value;
		}
	}
}
