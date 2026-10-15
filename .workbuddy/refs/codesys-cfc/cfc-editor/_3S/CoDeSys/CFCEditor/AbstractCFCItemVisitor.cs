using System;
using System.Collections;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal abstract class AbstractCFCItemVisitor : ICFCItemVisitor2, ICFCItemVisitor
{
	public void Visit(ICFCImplementationObject impl)
	{
		if (impl == null)
		{
			throw new ArgumentNullException("impl");
		}
		if (DoAction(impl))
		{
			AcceptChildren(impl.Items);
		}
		DoActionFinal(impl);
	}

	public void Visit(ICFCElement item)
	{
		//IL_005d: Unknown result type (might be due to invalid IL or missing references)
		if (item == null)
		{
			throw new ArgumentNullException("item");
		}
		if (DoAction(item))
		{
			AcceptChildren(item.Inputs);
			AcceptChildren(item.Outputs);
			AcceptChildren(item.Texts);
			AcceptChildren(item.Parameters);
			AcceptChildren(item.Items);
			if (item is ICFCElement4)
			{
				AcceptChildren(((ICFCElement4)item).PreparedParameters);
			}
		}
		DoActionFinal(item);
	}

	public void Visit(ICFCText item)
	{
		if (item == null)
		{
			throw new ArgumentNullException("item");
		}
		DoAction(item);
	}

	public void Visit(ICFCPin item)
	{
		if (item == null)
		{
			throw new ArgumentNullException("item");
		}
		DoAction(item);
	}

	public void Visit(ICFCConnection item)
	{
		if (item == null)
		{
			throw new ArgumentNullException("item");
		}
		DoAction(item);
	}

	public void Visit(ICFCParameter item)
	{
		if (item == null)
		{
			throw new ArgumentNullException("item");
		}
		DoAction(item);
	}

	public void Visit(ICFCPage item)
	{
		if (item == null)
		{
			throw new ArgumentNullException("item");
		}
		if (DoAction(item))
		{
			((ICFCItem)item.Name).Accept((ICFCItemVisitor)(object)this);
			((ICFCItem)item.Description).Accept((ICFCItemVisitor)(object)this);
		}
		DoActionFinal(item);
	}

	protected virtual bool DoAction(ICFCImplementationObject item)
	{
		return true;
	}

	protected virtual void DoActionFinal(ICFCImplementationObject item)
	{
	}

	protected virtual bool DoAction(ICFCElement item)
	{
		return true;
	}

	protected virtual void DoActionFinal(ICFCElement item)
	{
	}

	protected virtual void DoAction(ICFCText item)
	{
	}

	protected virtual void DoAction(ICFCPin item)
	{
	}

	protected virtual void DoAction(ICFCConnection item)
	{
	}

	protected virtual void DoAction(ICFCParameter item)
	{
	}

	protected virtual bool DoAction(ICFCPage item)
	{
		return true;
	}

	protected virtual void DoActionFinal(ICFCPage item)
	{
	}

	private void AcceptChildren(ICFCItemList list)
	{
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		if (list == null)
		{
			return;
		}
		foreach (ICFCItem item in (IEnumerable)list)
		{
			item.Accept((ICFCItemVisitor)(object)this);
		}
	}
}
