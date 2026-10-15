#define DEBUG
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCObject;

public abstract class AbstractCFCElement : AbstractCFCItem, ICFCElement6, ICFCElement5, ICFCElement4, ICFCElement3, ICFCElement2, ICFCElement, ICFCItem, IGenericObject, IArchivable, ICloneable, IComparable
{
	[DefaultSerialization("OwningPageId")]
	[StorageVersion("3.5.0.0")]
	[StorageDefaultValue(-1L)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected long _owningPageId = -1L;

	private PageArea _pageArea;

	public abstract int MinInputPinCount { get; }

	public abstract int MaxInputPinCount { get; }

	public abstract int MinOutputPinCount { get; }

	public abstract int MaxOutputPinCount { get; }

	public abstract bool HasEnEno { get; }

	public abstract bool EnEno { get; set; }

	public abstract KindOfCall KindOfCall { get; set; }

	public abstract ICFCItemList Inputs { get; }

	public abstract ICFCItemList Outputs { get; }

	public abstract ICFCItemList Texts { get; }

	public abstract ICFCItemList Parameters { get; }

	public abstract ICFCItemList Items { get; }

	public virtual ICFCItemList PreparedParameters
	{
		get
		{
			return null;
		}
		set
		{
		}
	}

	public virtual bool ContainsExtensibleInputs
	{
		get
		{
			return false;
		}
		set
		{
		}
	}

	public virtual bool CanForceValue => false;

	public virtual bool Forced
	{
		get
		{
			return false;
		}
		set
		{
		}
	}

	public ICFCPage OwningPage
	{
		get
		{
			ICFCImplementationObject @object = base.Object;
			if (@object == null)
			{
				return null;
			}
			ICFCItem obj = @object.Find(_owningPageId);
			return (ICFCPage)(object)((obj is ICFCPage) ? obj : null);
		}
		set
		{
			//IL_0069: Unknown result type (might be due to invalid IL or missing references)
			//IL_0073: Expected O, but got Unknown
			//IL_002c: Unknown result type (might be due to invalid IL or missing references)
			//IL_0036: Expected O, but got Unknown
			if (value != OwningPage)
			{
				ICFCPage owningPage = OwningPage;
				_owningPageId = ((value != null) ? ((ICFCItem)value).Id : (-1));
				OnItemChanged(new CFCItemChangedEventArgs((ICFCItem)(object)this, "OwningPage", (object)owningPage, (object)value));
			}
			else if (OwningPage == null && _owningPageId >= 0)
			{
				_owningPageId = -1L;
				OnItemChanged(new CFCItemChangedEventArgs((ICFCItem)(object)this, "OwningPageId", (object)_owningPageId, (object)(-1)));
			}
		}
	}

	public long OwningPageId
	{
		get
		{
			if (OwningPage != null)
			{
				return _owningPageId;
			}
			return -1L;
		}
	}

	public PageArea PageArea
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			return _pageArea;
		}
		set
		{
			//IL_0000: Unknown result type (might be due to invalid IL or missing references)
			//IL_0002: Unknown result type (might be due to invalid IL or missing references)
			//IL_000a: Unknown result type (might be due to invalid IL or missing references)
			//IL_000f: Unknown result type (might be due to invalid IL or missing references)
			//IL_0011: Unknown result type (might be due to invalid IL or missing references)
			//IL_0012: Unknown result type (might be due to invalid IL or missing references)
			//IL_001e: Unknown result type (might be due to invalid IL or missing references)
			//IL_0024: Unknown result type (might be due to invalid IL or missing references)
			//IL_002a: Unknown result type (might be due to invalid IL or missing references)
			//IL_0034: Expected O, but got Unknown
			if (value != _pageArea)
			{
				PageArea pageArea = _pageArea;
				_pageArea = value;
				OnItemChanged(new CFCItemChangedEventArgs((ICFCItem)(object)this, "PageArea", (object)pageArea, (object)value));
			}
		}
	}

	[DefaultSerialization("PageArea")]
	[StorageVersion("3.5.0.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected int ThePageArea
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			//IL_0007: Expected I4, but got Unknown
			return (int)_pageArea;
		}
		set
		{
			try
			{
				PageArea = (PageArea)value;
			}
			catch
			{
				PageArea = (PageArea)0;
			}
		}
	}

	public bool UsesParameterInitialization
	{
		get
		{
			if (Parameters != null)
			{
				return Parameters.Count > 0;
			}
			return false;
		}
	}

	public abstract IInputAssistantCategory[] GetInputAssistantCategoriesForText(ICFCText text);

	public override void Accept(ICFCItemVisitor visitor)
	{
		if (visitor == null)
		{
			throw new ArgumentNullException("visitor");
		}
		visitor.Visit((ICFCElement)(object)this);
	}

	internal ICFCConnection GetInputConnection(int nInput)
	{
		if (Inputs != null && nInput >= 0 && nInput < Inputs.Count)
		{
			ICFCPin pin = default(ICFCPin);
			ref ICFCPin reference = ref pin;
			ICFCItem obj = Inputs[nInput];
			reference = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
			Debug.Assert(pin != null);
			CollectItemsVisitor collectItemsVisitor = new CollectItemsVisitor(delegate(ICFCItem item)
			{
				ICFCConnection val = (ICFCConnection)(object)((item is ICFCConnection) ? item : null);
				return val != null && val.DestinationPin == pin;
			});
			ICFCImplementationObject @object = base.Object;
			if (@object != null)
			{
				@object.Accept((ICFCItemVisitor)(object)collectItemsVisitor);
			}
			using (IEnumerator<ICFCItem> enumerator = collectItemsVisitor.Result.GetEnumerator())
			{
				if (enumerator.MoveNext())
				{
					ICFCItem current = enumerator.Current;
					return (ICFCConnection)(object)((current is ICFCConnection) ? current : null);
				}
			}
			return null;
		}
		return null;
	}

	internal IEnumerable<ICFCConnection> GetOutputConnections(int nOutput)
	{
		if (Outputs == null || nOutput < 0 || nOutput >= Outputs.Count)
		{
			yield break;
		}
		ICFCPin pin = default(ICFCPin);
		ref ICFCPin reference = ref pin;
		ICFCItem obj = Outputs[nOutput];
		reference = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
		Debug.Assert(pin != null);
		CollectItemsVisitor collectItemsVisitor = new CollectItemsVisitor(delegate(ICFCItem item)
		{
			ICFCConnection val = (ICFCConnection)(object)((item is ICFCConnection) ? item : null);
			return val != null && val.SourcePin == pin;
		});
		ICFCImplementationObject @object = Object;
		if (@object != null)
		{
			@object.Accept((ICFCItemVisitor)(object)collectItemsVisitor);
		}
		if (collectItemsVisitor.Result == null || collectItemsVisitor.Result.Count() == 0)
		{
			yield break;
		}
		foreach (ICFCItem item in collectItemsVisitor.Result)
		{
			yield return (ICFCConnection)(object)((item is ICFCConnection) ? item : null);
		}
	}

	internal IEnumerable<ICFCConnection> GetInputConnections(int nInput)
	{
		if (Inputs == null || nInput < 0 || nInput >= Inputs.Count)
		{
			yield break;
		}
		ICFCPin pin = default(ICFCPin);
		ref ICFCPin reference = ref pin;
		ICFCItem obj = Inputs[nInput];
		reference = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
		Debug.Assert(pin != null);
		CollectItemsVisitor collectItemsVisitor = new CollectItemsVisitor(delegate(ICFCItem item)
		{
			ICFCConnection val = (ICFCConnection)(object)((item is ICFCConnection) ? item : null);
			return val != null && val.DestinationPin == pin;
		});
		ICFCImplementationObject @object = Object;
		if (@object != null)
		{
			@object.Accept((ICFCItemVisitor)(object)collectItemsVisitor);
		}
		if (collectItemsVisitor.Result == null || collectItemsVisitor.Result.Count() == 0)
		{
			yield break;
		}
		foreach (ICFCItem item in collectItemsVisitor.Result)
		{
			yield return (ICFCConnection)(object)((item is ICFCConnection) ? item : null);
		}
	}

	public IEnumerable<ICFCConnection> GetConnections()
	{
		LList<ICFCConnection> lList = new LList<ICFCConnection>();
		if (Inputs != null && Inputs.Count > 0)
		{
			for (int i = 0; i < Inputs.Count; i++)
			{
				IEnumerable<ICFCConnection> inputConnections = GetInputConnections(i);
				if (inputConnections != null)
				{
					lList.AddRange(inputConnections);
				}
			}
		}
		if (Outputs != null && Outputs.Count > 0)
		{
			for (int j = 0; j < Outputs.Count; j++)
			{
				IEnumerable<ICFCConnection> inputConnections = GetOutputConnections(j);
				if (inputConnections != null && inputConnections.Count() > 0)
				{
					lList.AddRange(inputConnections);
				}
			}
		}
		return lList;
	}
}
