using System.Collections.Generic;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

internal class SFCSnippetsCollector : AbstractSFCItemProcessor
{
	private IList<KeyValuePair<long, string>> _textSnippets = new LList<KeyValuePair<long, string>>();

	public IList<KeyValuePair<long, string>> Snippets => _textSnippets;

	private void Add(ISFCAttribute sfcAttribute)
	{
		string value = sfcAttribute.Value.Value;
		if (!string.IsNullOrWhiteSpace(value))
		{
			_textSnippets.Add(new KeyValuePair<long, string>(((ISFCItem)sfcAttribute).Id, value));
		}
	}

	protected override void Process(ISFCStep sfcstep)
	{
		Add(sfcstep.EntryAction);
		Add(sfcstep.ExitAction);
		Add(sfcstep.MainAction);
	}

	protected override void Process(ISFCTransition sfctrans)
	{
		Add(((ISFCElement)sfctrans).Name);
	}

	protected override void Process(ISFCActionAssociation sfcaa)
	{
		Add(((ISFCElement)sfcaa).Name);
	}
}
