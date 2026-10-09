using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Text;
using System.Windows.Forms;
using System.Xml;

namespace Inovance.InoPro.InoControls.Common;

public static class DialogHelper
{
	private static Dictionary<Guid, DialogState> s_states = new Dictionary<Guid, DialogState>();

	private static bool IntersectsAnyVisibleScreen(Point ptLocation, Size size)
	{
		Rectangle rectangle = new Rectangle(ptLocation, size);
		Screen[] allScreens = Screen.AllScreens;
		foreach (Screen screen in allScreens)
		{
			if (rectangle.IntersectsWith(screen.Bounds))
			{
				return true;
			}
		}
		return false;
	}

	public static void LoadStatesFromStream(Stream stream)
	{
		if (stream == null)
		{
			throw new ArgumentNullException("stream");
		}
		try
		{
			XmlDocument xmlDocument = new XmlDocument();
			xmlDocument.Load(stream);
			s_states.Clear();
			foreach (XmlNode childNode in xmlDocument.DocumentElement.ChildNodes)
			{
				if (!(childNode is XmlElement) || !(((XmlElement)childNode).Name == "State"))
				{
					continue;
				}
				try
				{
					Guid key = new Guid(((XmlElement)childNode)["GUID"].InnerXml);
					DialogState dialogState = new DialogState();
					XmlElement xmlElement = ((XmlElement)childNode)["Maximized"];
					if (xmlElement != null)
					{
						dialogState.Maximized = bool.Parse(xmlElement.InnerXml);
					}
					dialogState.Size.Width = int.Parse(((XmlElement)childNode)["Width"].InnerXml);
					dialogState.Size.Height = int.Parse(((XmlElement)childNode)["Height"].InnerXml);
					dialogState.Location.X = int.Parse(((XmlElement)childNode)["X"].InnerXml);
					dialogState.Location.Y = int.Parse(((XmlElement)childNode)["Y"].InnerXml);
					XmlElement xmlElement2 = ((XmlElement)childNode)["AdditionalSettings"];
					if (xmlElement2 != null)
					{
						dialogState.OptAdditionalSettings = new Dictionary<string, string>();
						foreach (XmlElement childNode2 in xmlElement2.ChildNodes)
						{
							if (childNode2 != null)
							{
								dialogState.OptAdditionalSettings[childNode2.Name] = childNode2.InnerXml;
							}
						}
					}
					s_states[key] = dialogState;
				}
				catch
				{
				}
			}
		}
		catch
		{
		}
	}

	public static void RestoreState(Form form, Guid stateGuid)
	{
		RestoreState(form, stateGuid, bWithPosition: false);
	}

	private static void RestoreState(Form form, Guid stateGuid, bool bWithPosition)
	{
		if (form == null)
		{
			throw new ArgumentNullException("form");
		}
		s_states.TryGetValue(stateGuid, out var value);
		if (value == null || value.Size.IsEmpty)
		{
			return;
		}
		try
		{
			if (form.MaximizeBox && value.Maximized)
			{
				form.WindowState = FormWindowState.Maximized;
			}
			else
			{
				form.Size = value.Size;
			}
			if (bWithPosition && !value.Maximized && IntersectsAnyVisibleScreen(value.Location, value.Size))
			{
				form.StartPosition = FormStartPosition.Manual;
				form.Location = value.Location;
			}
			if (form is IDialogStateExtension dialogStateExtension && value.OptAdditionalSettings != null)
			{
				dialogStateExtension.SetAdditionalSettings(value.OptAdditionalSettings);
			}
		}
		catch
		{
		}
	}

	public static void RestoreStateWithPosition(Form form, Guid stateGuid)
	{
		RestoreState(form, stateGuid, bWithPosition: true);
	}

	public static void SaveStatesToStream(Stream stream)
	{
		if (stream == null)
		{
			throw new ArgumentNullException("stream");
		}
		using XmlTextWriter xmlTextWriter = new XmlTextWriter(stream, Encoding.Default);
		xmlTextWriter.Formatting = Formatting.Indented;
		xmlTextWriter.WriteStartDocument();
		xmlTextWriter.WriteStartElement("DialogHelper");
		foreach (KeyValuePair<Guid, DialogState> s_state in s_states)
		{
			xmlTextWriter.WriteStartElement("State");
			xmlTextWriter.WriteElementString("GUID", s_state.Key.ToString("B"));
			xmlTextWriter.WriteElementString("Maximized", s_state.Value.Maximized.ToString());
			xmlTextWriter.WriteElementString("Width", s_state.Value.Size.Width.ToString());
			xmlTextWriter.WriteElementString("Height", s_state.Value.Size.Height.ToString());
			xmlTextWriter.WriteElementString("X", s_state.Value.Location.X.ToString());
			xmlTextWriter.WriteElementString("Y", s_state.Value.Location.Y.ToString());
			if (s_state.Value.OptAdditionalSettings != null)
			{
				xmlTextWriter.WriteStartElement("AdditionalSettings");
				foreach (KeyValuePair<string, string> optAdditionalSetting in s_state.Value.OptAdditionalSettings)
				{
					xmlTextWriter.WriteElementString(optAdditionalSetting.Key, optAdditionalSetting.Value);
				}
				xmlTextWriter.WriteEndElement();
			}
			xmlTextWriter.WriteEndElement();
		}
		xmlTextWriter.WriteEndElement();
		xmlTextWriter.WriteEndDocument();
	}

	public static void StoreState(Form form, Guid stateGuid)
	{
		if (form == null)
		{
			throw new ArgumentNullException("form");
		}
		DialogState dialogState = new DialogState
		{
			Size = form.Size,
			Location = form.Location,
			Maximized = (form.MaximizeBox && form.WindowState == FormWindowState.Maximized)
		};
		if (form is IDialogStateExtension dialogStateExtension)
		{
			dialogState.OptAdditionalSettings = dialogStateExtension.GetAdditionalSettings();
		}
		s_states[stateGuid] = dialogState;
	}
}
