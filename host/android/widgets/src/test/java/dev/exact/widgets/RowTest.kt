package dev.exact.widgets

import org.json.JSONObject
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config
import java.io.File

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [34], manifest = Config.NONE)
class RowTest {
    @Test
    fun a_row_reads_its_titles_preview_and_parameters_and_defaults_each_parameter() {
        val row = Row.parse(JSONObject("""
            {"kind":"next-trains","title":"Next Trains","description":"Departures.","preview":{"station":"Mountain View"},
             "requiresSecrets":true,"defaultWidthDp":250,"defaultHeightDp":110,
             "configuration":{"parameters":[
               {"name":"rows","type":"enum","title":"Departures","default":"two",
                "values":[{"value":"one","title":"1"},{"value":"two"}]},
               {"name":"book","type":"entity","title":"Book","entity":"book","entityTitle":"Book"}
             ]}}
        """))
        assertEquals("Next Trains", row.title)
        assertEquals("Mountain View", JSONObject(row.preview).getString("station"))
        assertTrue(row.requiresSecrets)
        assertEquals(250f, row.defaultWidthDp, 0.01f)
        assertEquals(110f, row.defaultHeightDp, 0.01f)
        assertEquals(2, row.parameters.size)
        val enumParam = row.parameters[0] as Row.Parameter.Enum
        assertEquals(listOf("one" to "1", "two" to "two"), enumParam.values)
        val entityParam = row.parameters[1] as Row.Parameter.Entity
        assertEquals("book", entityParam.entity)
        assertEquals("Book", entityParam.entityTitle)

        val defaults = row.defaults()
        assertEquals("two", defaults.getString("rows"))
        assertTrue(defaults.isNull("book"))
        // Sorted keys: "book" precedes "rows".
        assertEquals("""{"book":null,"rows":"two"}""", row.canonicalize(null))
    }

    @Test
    fun canonicalize_drops_unknown_keys_resets_removed_enums_and_preserves_unknown_entity_ids() {
        val row = Row.parse(JSONObject("""
            {"kind":"shelf","configuration":{"parameters":[
              {"name":"layout","type":"enum","title":"Layout","default":"compact",
               "values":[{"value":"compact","title":"Compact"},{"value":"full","title":"Full"}]},
              {"name":"book","type":"entity","title":"Book","entity":"book","entityTitle":"Book"}
            ]}}
        """))
        val saved = JSONObject("""{"layout":"removed","book":"saved-after-signout","obsolete":"x"}""")
        assertEquals("""{"book":"saved-after-signout","layout":"compact"}""", row.canonicalize(saved))
    }

    @Test
    fun a_bare_row_takes_its_kind_as_its_title_and_has_no_parameters() {
        val row = Row.parse(JSONObject("""{"kind":"library"}"""))
        assertEquals("library", row.title)
        assertEquals("{}", row.preview)
        assertFalse(row.requiresSecrets)
        assertEquals(0, row.parameters.size)
        assertEquals("{}", row.defaults().toString())
        assertNull(row.canonicalize(JSONObject("""{"x":1}""")))
    }

    @Test
    fun content_entities_read_published_entries_in_order_and_filter_title_and_description() {
        val context = RuntimeEnvironment.getApplication()
        val file = File(context.filesDir, "exact-content-index.json")
        try {
            file.writeText("""{"entries":[
                {"kind":"book","id":"b1","title":"Dune","description":"Frank Herbert","url":"/books/b1"},
                {"kind":"author","id":"a1","title":"Ursula","description":"Le Guin","url":"/authors/a1"},
                {"kind":"book","id":"b2","title":"Left Hand of Darkness","description":"Sci-fi classic","url":"/books/b2"}
            ]}""")
            val books = ContentEntities.read(context, "book")
            assertEquals(listOf("b1", "b2"), books.map { it.id })
            assertEquals(listOf("b1"), ContentEntities.filter(books, "herbert").map { it.id })
            assertEquals(listOf("b2"), ContentEntities.filter(books, "darkness").map { it.id })
            assertEquals(listOf("b1", "b2"), ContentEntities.filter(books, "  ").map { it.id })
        } finally {
            file.delete()
        }
    }
}
