using System;
using _3S.CoDeSys.PropertyView;

namespace _3S.CoDeSys.SFCEditor;

internal class EmbeddedObjectPropertyViewRendererFactory : IPropertyViewRendererFactory
{
	private EmbeddedObjectPropertyViewRenderer _renderer;

	internal EmbeddedObjectPropertyViewRendererFactory()
	{
		_renderer = new EmbeddedObjectPropertyViewRenderer();
	}

	public IPropertyViewRenderer CreatePropertyViewRenderer(Guid guid)
	{
		return (IPropertyViewRenderer)(object)_renderer;
	}
}
