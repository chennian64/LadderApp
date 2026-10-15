using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{72F2B13F-5349-4a8a-BBE6-2BCCF3F42179}")]
[StorageVersion("3.3.0.0")]
public class CFCText : AbstractCFCText
{
	[DefaultSerialization("Text")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stText = string.Empty;

	[DefaultSerialization("Modifiable")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private bool _bModifiable = true;

	public override bool Modifiable
	{
		get
		{
			return _bModifiable;
		}
		set
		{
			_bModifiable = value;
		}
	}

	public override string Text
	{
		get
		{
			return _stText;
		}
		set
		{
			//IL_003b: Unknown result type (might be due to invalid IL or missing references)
			//IL_0045: Expected O, but got Unknown
			if (value == null)
			{
				throw new ArgumentNullException();
			}
			if (value != _stText && _bModifiable)
			{
				string stText = _stText;
				_stText = value;
				OnItemChanged(new CFCItemChangedEventArgs((ICFCItem)(object)this, "Text", (object)stText, (object)_stText));
			}
		}
	}

	public override IInputAssistantCategory[] InputAssistantCategories
	{
		get
		{
			if (!(base.Owner is AbstractCFCElement))
			{
				return null;
			}
			return ((AbstractCFCElement)base.Owner).GetInputAssistantCategoriesForText((ICFCText)(object)this);
		}
	}
}
