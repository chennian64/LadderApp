using System;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.IECTextEditor;
using _3S.CoDeSys.ImplementationObject;
using _3S.CoDeSys.STObject;
using _3S.CoDeSys.TextDocument;

namespace _3S.CoDeSys.BasicNWLEditor;

internal class STSnippetTextDocumentProvider : ITextDocumentProvider
{
	public ITextDocument GetTextDocument(IObject obj)
	{
		IActionObject val = (IActionObject)(object)((obj is IActionObject) ? obj : null);
		if (val != null)
		{
			IImplementationObject implementation = val.Implementation;
			ISTImplementationObject val2 = (ISTImplementationObject)(object)((implementation is ISTImplementationObject) ? implementation : null);
			if (val2 != null)
			{
				return val2.TextDocument;
			}
		}
		throw new ArgumentException("Wrong type.");
	}
}
