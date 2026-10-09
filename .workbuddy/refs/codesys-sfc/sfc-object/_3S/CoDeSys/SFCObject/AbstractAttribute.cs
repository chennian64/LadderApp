using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{9A75F526-C78D-498d-8FED-1514FA2DA986}")]
[StorageVersion("3.3.0.0")]
public abstract class AbstractAttribute : ReadOnlyAttribute
{
	[DefaultSerialization("Factory")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected Guid _factory;

	[DefaultSerialization("Id")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected Guid _id;

	[DefaultSerialization("Identifier")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected string _identifier;

	[DefaultSerialization("Parent")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected Guid _parent;

	[DefaultSerialization("Description")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected string _description = string.Empty;

	public Guid Factory
	{
		get
		{
			CheckFactory();
			return _factory;
		}
		set
		{
			_factory = value;
			_bReadOnlyInst = _factory != Guid.Empty;
		}
	}

	public Guid ParentCategory
	{
		get
		{
			CheckFactory();
			return _parent;
		}
		set
		{
			CheckReadOnly();
			_parent = value;
		}
	}

	public Guid Id
	{
		get
		{
			CheckFactory();
			return _id;
		}
		set
		{
			CheckReadOnly();
			_id = value;
		}
	}

	public string Identifier
	{
		get
		{
			CheckFactory();
			return _identifier;
		}
		set
		{
			CheckReadOnly();
			_identifier = value;
		}
	}

	public string Title
	{
		get
		{
			CheckFactory();
			if (_factory != Guid.Empty)
			{
				ISFCLocalizer localizer = LocalizerManager.Singleton.GetLocalizer(_factory);
				if (localizer != null)
				{
					string text = StringIdPrefix + "." + Identifier + "." + SFCAttributeFactory.TOKEN_TITLE;
					string localizedString = localizer.GetLocalizedString(text);
					if (localizedString != null && localizedString != string.Empty)
					{
						return localizedString;
					}
				}
			}
			return Identifier;
		}
		set
		{
			throw new InvalidOperationException("Title can not be set but is derived from the Identifier");
		}
	}

	public string Description
	{
		get
		{
			CheckFactory();
			if (_factory != Guid.Empty)
			{
				ISFCLocalizer localizer = LocalizerManager.Singleton.GetLocalizer(_factory);
				if (localizer != null)
				{
					string text = StringIdPrefix + "." + Identifier + "." + SFCAttributeFactory.TOKEN_DESCRIPTION;
					string localizedString = localizer.GetLocalizedString(text);
					if (localizedString != null && localizedString != string.Empty)
					{
						return localizedString;
					}
				}
			}
			return Identifier;
		}
		set
		{
			CheckReadOnly();
			_description = value;
		}
	}

	public abstract string StringIdPrefix { get; }

	protected void CheckFactory()
	{
		if (_factory == Guid.Empty)
		{
			throw new InvalidOperationException("No factory set yet!");
		}
	}
}
